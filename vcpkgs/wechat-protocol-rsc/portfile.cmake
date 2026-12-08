set(VCPKG_BUILD_TYPE release)
set(VCPKG_POLICY_MISMATCHED_NUMBER_OF_BINARIES enabled)

# Packages agent-wechat wechat-protocol (Rust) as shared libraries following the
# repo's -rsc convention:
#   libwechat-protocol-rsn  upstream Rust dylib (Rust ABI)
#   libwechat-protocol-rsc  small C ABI wrapper (crate/)
#
# Upstream lives in a monorepo:
#   packages/native-client-rust/Cargo.toml                  (workspace root)
#   packages/native-client-rust/crates/wechat-protocol/     (crate)
#
# SHA512: placeholder; first vcpkg install reports the real hash, then fill it.
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO thisnick/agent-wechat
    REF "v${VERSION}"
    SHA512 0
    HEAD_REF main
    GITHUB_HOST "https://gh-proxy.com/https://github.com"
)

vcpkg_check_linkage(ONLY_DYNAMIC_LIBRARY)

find_program(CARGO_EXECUTABLE NAMES cargo REQUIRED)
find_program(RUSTC_EXECUTABLE NAMES rustc REQUIRED)
if(VCPKG_TARGET_IS_LINUX)
    find_program(PATCHELF_EXECUTABLE NAMES patchelf REQUIRED)
elseif(VCPKG_TARGET_IS_OSX)
    find_program(INSTALL_NAME_TOOL_EXECUTABLE NAMES install_name_tool)
endif()

if(VCPKG_TARGET_IS_LINUX)
    if(VCPKG_TARGET_ARCHITECTURE STREQUAL "x64")
        set(_rust_target "x86_64-unknown-linux-gnu")
    elseif(VCPKG_TARGET_ARCHITECTURE STREQUAL "arm64")
        set(_rust_target "aarch64-unknown-linux-gnu")
        find_program(_aarch64_linux_gcc NAMES aarch64-linux-gnu-gcc REQUIRED)
        find_program(_aarch64_linux_ar NAMES aarch64-linux-gnu-ar REQUIRED)
        set(ENV{CARGO_TARGET_AARCH64_UNKNOWN_LINUX_GNU_LINKER} "${_aarch64_linux_gcc}")
        set(ENV{AR_aarch64_unknown_linux_gnu} "${_aarch64_linux_ar}")
    else()
        message(FATAL_ERROR "Unsupported Linux architecture: ${VCPKG_TARGET_ARCHITECTURE}")
    endif()
elseif(VCPKG_TARGET_IS_OSX)
    if(VCPKG_TARGET_ARCHITECTURE STREQUAL "x64")
        set(_rust_target "x86_64-apple-darwin")
    elseif(VCPKG_TARGET_ARCHITECTURE STREQUAL "arm64")
        set(_rust_target "aarch64-apple-darwin")
    else()
        message(FATAL_ERROR "Unsupported macOS architecture: ${VCPKG_TARGET_ARCHITECTURE}")
    endif()
else()
    message(FATAL_ERROR "Unsupported platform for wechat-protocol-rsc")
endif()

if(VCPKG_TARGET_IS_LINUX)
    set(_lib_suffix ".so")
else()
    set(_lib_suffix ".dylib")
endif()

# --- feature selection -----------------------------------------------------
# Map vcpkg features to cargo features. Always enable one crypto backend.
set(_features "")
foreach(_feature IN LISTS FEATURES)
    if(_feature STREQUAL "pure-rust-crypto"
       OR _feature STREQUAL "openssl-crypto"
       OR _feature STREQUAL "voice-silk")
        list(APPEND _features "${_feature}")
    endif()
endforeach()
set(_has_crypto OFF)
if("pure-rust-crypto" IN_LIST _features OR "openssl-crypto" IN_LIST _features)
    set(_has_crypto ON)
endif()
if(NOT _has_crypto)
    list(APPEND _features "pure-rust-crypto")
endif()
string(REPLACE ";" "," _features_csv "${_features}")

# --- paths -----------------------------------------------------------------
set(_workspace "${SOURCE_PATH}/packages/native-client-rust")
set(_upstream_crate "${_workspace}/crates/wechat-protocol")
set(_crate_dir "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-crate")
set(_cargo_home "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-cargo-home")
set(_cargo_target_capi "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-cargo-target-capi")
set(_cargo_target_dylib "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-cargo-target-dylib")

set(_cargo_home_backup "$ENV{CARGO_HOME}")
set(_cargo_target_backup "$ENV{CARGO_TARGET_DIR}")

file(REMOVE_RECURSE "${_crate_dir}" "${_cargo_home}"
                    "${_cargo_target_capi}" "${_cargo_target_dylib}")
file(MAKE_DIRECTORY "${_cargo_home}")
file(COPY "${CMAKE_CURRENT_LIST_DIR}/crate" DESTINATION "${CURRENT_BUILDTREES_DIR}")
file(RENAME "${CURRENT_BUILDTREES_DIR}/crate" "${_crate_dir}")

# Point the bundled wrapper at the extracted upstream crate.
set(_crate_toml "${_crate_dir}/Cargo.toml")
file(READ "${_crate_toml}" _crate_toml_content)
string(REPLACE "path = \"../wechat-protocol\""
               "path = \"${_upstream_crate}\""
               _crate_toml_content "${_crate_toml_content}")
string(REGEX REPLACE "version = \"[0-9]+\\.[0-9]+\\.[0-9]+\""
                     "version = \"${VERSION}\""
                     _crate_toml_content "${_crate_toml_content}")
file(WRITE "${_crate_toml}" "${_crate_toml_content}")

set(ENV{CARGO_HOME} "${_cargo_home}")
# dylib needs symbols + .rustc metadata; strip=symbols would break it.
set(ENV{CARGO_PROFILE_RELEASE_STRIP} "debuginfo")

# 1) wrapper cdylib: C ABI
set(ENV{CARGO_TARGET_DIR} "${_cargo_target_capi}")
message(STATUS "Building wechat-protocol-rsc wrapper cdylib for ${_rust_target} (features: ${_features_csv})")
vcpkg_execute_required_process(
    COMMAND "${CARGO_EXECUTABLE}" build -j1 --release --target "${_rust_target}"
            --no-default-features --features "${_features_csv}"
            --manifest-path "${_crate_toml}"
    WORKING_DIRECTORY "${_crate_dir}"
    LOGNAME "build-wechat-protocol-rsc-cdylib-${TARGET_TRIPLET}"
)

set(_capi_built "${_cargo_target_capi}/${_rust_target}/release/libwechat_protocol_rsc${_lib_suffix}")
file(INSTALL "${_capi_built}" DESTINATION "${CURRENT_PACKAGES_DIR}/lib"
     RENAME "libwechat-protocol-rsc${_lib_suffix}")
if(VCPKG_TARGET_IS_LINUX)
    vcpkg_execute_required_process(
        COMMAND "${PATCHELF_EXECUTABLE}" --set-soname "libwechat-protocol-rsc${_lib_suffix}"
                "${CURRENT_PACKAGES_DIR}/lib/libwechat-protocol-rsc${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "patchelf-wechat-protocol-rsc-${TARGET_TRIPLET}"
    )
elseif(VCPKG_TARGET_IS_OSX AND INSTALL_NAME_TOOL_EXECUTABLE)
    vcpkg_execute_required_process(
        COMMAND "${INSTALL_NAME_TOOL_EXECUTABLE}" -id "@rpath/libwechat-protocol-rsc${_lib_suffix}"
                "${CURRENT_PACKAGES_DIR}/lib/libwechat-protocol-rsc${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "install-name-wechat-protocol-rsc-${TARGET_TRIPLET}"
    )
endif()

# 2) upstream dylib: Rust ABI
set(_upstream_manifest "${_upstream_crate}/Cargo.toml")
file(READ "${_upstream_manifest}" _upstream_manifest_orig)
file(WRITE "${_upstream_manifest}" "${_upstream_manifest_orig}\n[lib]\ncrate-type = [\"dylib\"]\n")

set(ENV{CARGO_TARGET_DIR} "${_cargo_target_dylib}")
message(STATUS "Building wechat-protocol upstream dylib for ${_rust_target} (features: ${_features_csv})")
vcpkg_execute_required_process(
    COMMAND "${CARGO_EXECUTABLE}" build -j1 --release --target "${_rust_target}"
            -p wechat-protocol --no-default-features --features "${_features_csv}"
            --manifest-path "${_workspace}/Cargo.toml"
    WORKING_DIRECTORY "${_workspace}"
    LOGNAME "build-wechat-protocol-rsn-dylib-${TARGET_TRIPLET}"
)

# Restore the upstream manifest.
file(WRITE "${_upstream_manifest}" "${_upstream_manifest_orig}")

set(_upstream_built "${_cargo_target_dylib}/${_rust_target}/release/libwechat_protocol${_lib_suffix}")
file(INSTALL "${_upstream_built}" DESTINATION "${CURRENT_PACKAGES_DIR}/lib"
     RENAME "libwechat-protocol-rsn${_lib_suffix}")
if(VCPKG_TARGET_IS_LINUX)
    vcpkg_execute_required_process(
        COMMAND "${PATCHELF_EXECUTABLE}" --set-soname "libwechat-protocol-rsn${_lib_suffix}"
                "${CURRENT_PACKAGES_DIR}/lib/libwechat-protocol-rsn${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "patchelf-wechat-protocol-rsn-${TARGET_TRIPLET}"
    )
elseif(VCPKG_TARGET_IS_OSX AND INSTALL_NAME_TOOL_EXECUTABLE)
    vcpkg_execute_required_process(
        COMMAND "${INSTALL_NAME_TOOL_EXECUTABLE}" -id "@rpath/libwechat-protocol-rsn${_lib_suffix}"
                "${CURRENT_PACKAGES_DIR}/lib/libwechat-protocol-rsn${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "install-name-wechat-protocol-rsn-${TARGET_TRIPLET}"
    )
endif()

# Restore cargo env
if(DEFINED _cargo_home_backup)
    set(ENV{CARGO_HOME} "${_cargo_home_backup}")
else()
    unset(ENV{CARGO_HOME})
endif()
if(DEFINED _cargo_target_backup)
    set(ENV{CARGO_TARGET_DIR} "${_cargo_target_backup}")
else()
    unset(ENV{CARGO_TARGET_DIR})
endif()

# --- install headers / pkg-config -----------------------------------------
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/crate/wechat-protocol-rsc.h"
     DESTINATION "${CURRENT_PACKAGES_DIR}/include")
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/crate/wechat-protocol-rsc.pc"
     DESTINATION "${CURRENT_PACKAGES_DIR}/lib/pkgconfig")

set(_pc "${CURRENT_PACKAGES_DIR}/lib/pkgconfig/wechat-protocol-rsc.pc")
file(READ "${_pc}" _pc_content)
string(REGEX REPLACE "\nVersion:[^\n]*" "\nVersion: ${VERSION}" _pc_content "${_pc_content}")
file(WRITE "${_pc}" "${_pc_content}")

# Strip only the C ABI library; keep the Rust dylib metadata intact.
find_program(STRIP_EXECUTABLE NAMES strip llvm-strip)
if(VCPKG_TARGET_IS_LINUX AND STRIP_EXECUTABLE)
    vcpkg_execute_required_process(
        COMMAND "${STRIP_EXECUTABLE}" --strip-unneeded
                "${CURRENT_PACKAGES_DIR}/lib/libwechat-protocol-rsc${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "strip-wechat-protocol-rsc-${TARGET_TRIPLET}"
    )
elseif(VCPKG_TARGET_IS_OSX AND STRIP_EXECUTABLE)
    execute_process(COMMAND "${STRIP_EXECUTABLE}" -x
                    "${CURRENT_PACKAGES_DIR}/lib/libwechat-protocol-rsc${_lib_suffix}")
endif()

vcpkg_fixup_pkgconfig()
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
if(EXISTS "${_upstream_crate}/LICENSE")
    set(_license_file "${_upstream_crate}/LICENSE")
else()
    set(_license_file "${SOURCE_PATH}/LICENSE")
endif()
vcpkg_install_copyright(FILE_LIST "${_license_file}")
