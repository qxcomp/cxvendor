set(VCPKG_BUILD_TYPE release)
set(VCPKG_POLICY_MISMATCHED_NUMBER_OF_BINARIES enabled)

vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO teloxide/teloxide
    REF "v${VERSION}"
    SHA512 0
    HEAD_REF master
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
    message(FATAL_ERROR "Unsupported platform for teloxide-rsc")
endif()

set(_crate_dir "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-crate")
set(_cargo_home "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-cargo-home")
set(_cargo_target_capi "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-cargo-target-capi")
set(_cargo_target_dylib "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-cargo-target-dylib")

set(_cargo_home_backup "$ENV{CARGO_HOME}")
set(_cargo_target_backup "$ENV{CARGO_TARGET_DIR}")

file(REMOVE_RECURSE "${CURRENT_BUILDTREES_DIR}/crate" "${_crate_dir}"
                    "${_cargo_home}" "${_cargo_target_capi}" "${_cargo_target_dylib}")
file(MAKE_DIRECTORY "${_cargo_home}")
file(COPY "${CMAKE_CURRENT_LIST_DIR}/crate" DESTINATION "${CURRENT_BUILDTREES_DIR}")
file(RENAME "${CURRENT_BUILDTREES_DIR}/crate" "${_crate_dir}")

# Point the bundled wrapper at the extracted upstream workspace and keep the
# wrapper version in sync with the port version.
set(_cargo_toml "${_crate_dir}/Cargo.toml")
file(READ "${_cargo_toml}" _cargo_toml_content)
string(REPLACE "../teloxide" "${SOURCE_PATH}" _cargo_toml_content "${_cargo_toml_content}")
string(REPLACE "version = \"0.17.0\"" "version = \"${VERSION}\"" _cargo_toml_content "${_cargo_toml_content}")
file(WRITE "${_cargo_toml}" "${_cargo_toml_content}")

set(ENV{CARGO_HOME} "${_cargo_home}")
set(ENV{CARGO_TARGET_DIR} "${_cargo_target_capi}")
# dylib needs symbols + .rustc metadata; strip=symbols would break it.
set(ENV{CARGO_PROFILE_RELEASE_STRIP} "debuginfo")

# 1) wrapper cdylib: C ABI
message(STATUS "Building teloxide-rsc wrapper cdylib for ${_rust_target}")
vcpkg_execute_required_process(
    COMMAND "${CARGO_EXECUTABLE}" build -j1 --release --target "${_rust_target}" --manifest-path "${_cargo_toml}"
    WORKING_DIRECTORY "${_crate_dir}"
    LOGNAME "build-teloxide-rsc-cdylib-${TARGET_TRIPLET}"
)

if(VCPKG_TARGET_IS_LINUX)
    set(_lib_suffix ".so")
else()
    set(_lib_suffix ".dylib")
endif()

set(_capi_built "${_cargo_target_capi}/${_rust_target}/release/libteloxide_rsc${_lib_suffix}")
file(INSTALL "${_capi_built}" DESTINATION "${CURRENT_PACKAGES_DIR}/lib" RENAME "libteloxide-rsc${_lib_suffix}")
if(VCPKG_TARGET_IS_LINUX)
    vcpkg_execute_required_process(
        COMMAND "${PATCHELF_EXECUTABLE}" --set-soname "libteloxide-rsc${_lib_suffix}" "${CURRENT_PACKAGES_DIR}/lib/libteloxide-rsc${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "patchelf-teloxide-rsc-${TARGET_TRIPLET}"
    )
elseif(VCPKG_TARGET_IS_OSX AND INSTALL_NAME_TOOL_EXECUTABLE)
    vcpkg_execute_required_process(
        COMMAND "${INSTALL_NAME_TOOL_EXECUTABLE}" -id "@rpath/libteloxide-rsc${_lib_suffix}" "${CURRENT_PACKAGES_DIR}/lib/libteloxide-rsc${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "install-name-teloxide-rsc-${TARGET_TRIPLET}"
    )
endif()

# 2) upstream dylib: Rust ABI
set(_upstream_manifest "${SOURCE_PATH}/crates/teloxide/Cargo.toml")
file(READ "${_upstream_manifest}" _upstream_manifest_orig)
file(WRITE "${_upstream_manifest}" "${_upstream_manifest_orig}\n[lib]\ncrate-type = [\"dylib\"]\n")

set(ENV{CARGO_TARGET_DIR} "${_cargo_target_dylib}")
message(STATUS "Building teloxide-rsn upstream dylib for ${_rust_target}")
vcpkg_execute_required_process(
    COMMAND "${CARGO_EXECUTABLE}" build -j1 --release --target "${_rust_target}"
            -p teloxide --no-default-features --features rustls
            --manifest-path "${SOURCE_PATH}/Cargo.toml"
    WORKING_DIRECTORY "${SOURCE_PATH}"
    LOGNAME "build-teloxide-rsn-dylib-${TARGET_TRIPLET}"
)

set(_upstream_built "${_cargo_target_dylib}/${_rust_target}/release/libteloxide${_lib_suffix}")
file(INSTALL "${_upstream_built}" DESTINATION "${CURRENT_PACKAGES_DIR}/lib" RENAME "libteloxide-rsn${_lib_suffix}")
if(VCPKG_TARGET_IS_LINUX)
    vcpkg_execute_required_process(
        COMMAND "${PATCHELF_EXECUTABLE}" --set-soname "libteloxide-rsn${_lib_suffix}" "${CURRENT_PACKAGES_DIR}/lib/libteloxide-rsn${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "patchelf-teloxide-rsn-${TARGET_TRIPLET}"
    )
elseif(VCPKG_TARGET_IS_OSX AND INSTALL_NAME_TOOL_EXECUTABLE)
    vcpkg_execute_required_process(
        COMMAND "${INSTALL_NAME_TOOL_EXECUTABLE}" -id "@rpath/libteloxide-rsn${_lib_suffix}" "${CURRENT_PACKAGES_DIR}/lib/libteloxide-rsn${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "install-name-teloxide-rsn-${TARGET_TRIPLET}"
    )
endif()

# Restore the upstream manifest (keep the checkout pristine for any later steps).
file(WRITE "${_upstream_manifest}" "${_upstream_manifest_orig}")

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

# Install headers / pkg-config
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/crate/teloxide-rsc.h" DESTINATION "${CURRENT_PACKAGES_DIR}/include")
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/crate/teloxide-rsc.pc" DESTINATION "${CURRENT_PACKAGES_DIR}/lib/pkgconfig")

set(_pc "${CURRENT_PACKAGES_DIR}/lib/pkgconfig/teloxide-rsc.pc")
file(READ "${_pc}" _pc_content)
string(REGEX REPLACE "\nVersion:[^\n]*" "\nVersion: ${VERSION}" _pc_content "${_pc_content}")
file(WRITE "${_pc}" "${_pc_content}")

# Strip only the C ABI library; keep Rust dylib metadata intact.
find_program(STRIP_EXECUTABLE NAMES strip llvm-strip)
if(VCPKG_TARGET_IS_LINUX AND STRIP_EXECUTABLE)
    vcpkg_execute_required_process(
        COMMAND "${STRIP_EXECUTABLE}" --strip-unneeded "${CURRENT_PACKAGES_DIR}/lib/libteloxide-rsc${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "strip-teloxide-rsc-${TARGET_TRIPLET}"
    )
elseif(VCPKG_TARGET_IS_OSX AND STRIP_EXECUTABLE)
    execute_process(COMMAND "${STRIP_EXECUTABLE}" -x "${CURRENT_PACKAGES_DIR}/lib/libteloxide-rsc${_lib_suffix}")
endif()

vcpkg_fixup_pkgconfig()
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
