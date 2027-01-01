set(VCPKG_BUILD_TYPE release)
set(VCPKG_POLICY_MISMATCHED_NUMBER_OF_BINARIES enabled)

# Builds libcfd-rsc from upstream apersomany/libcfd (tag 0.4.1) plus the
# bundled C ABI wrapper crate (crate/), following
# /mnt/sda5/aurci2/pkgrepos/libcfd-rsc/PKGBUILD.
#
# Produces:
#   libcfd-rsc.{so|dylib}  C ABI (wrapper cdylib)
#   libcfd-rsn.{so|dylib}  Rust ABI (upstream dylib)
#   tools/libcfd-rsc/libcfd-*  upstream examples
#
# SHA512 measured from the apersomany/libcfd 0.4.1 GitHub archive.
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO apersomany/libcfd
    REF "0.4.1"
    SHA512 8005b6673a6824339bed28bfb0f229aa9082a1705bb4e30ee36149a82b23980918e4a96eb4c1f1429b393ca03ef0c0e6f3eac44b9fcd166cb38a135d00281ae6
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
    message(FATAL_ERROR "Unsupported platform for libcfd-rsc")
endif()

set(_cargo_home "$ENV{CARGO_HOME}")
if("${_cargo_home}" STREQUAL "")
    # Share registry cache across triplets/builds; do not delete it per build.
    set(_cargo_home "${CURRENT_BUILDTREES_DIR}/cargo-home")
endif()
set(_cargo_target_dir "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-cargo-target")
set(_cargo_target_capi "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-cargo-target-capi")
set(_capi_dir "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-capi")

set(_cargo_home_backup "$ENV{CARGO_HOME}")
set(_cargo_target_backup "$ENV{CARGO_TARGET_DIR}")

file(REMOVE_RECURSE "${_cargo_target_dir}" "${_cargo_target_capi}" "${_capi_dir}")
file(MAKE_DIRECTORY "${_cargo_home}")
if(NOT EXISTS "${_cargo_home}/registry")
    message(STATUS "libcfd-rsc: no Cargo registry cache found at ${_cargo_home}; first build will update crates.io index and download crates. Reuse cache by setting CARGO_HOME=/path/to/cargo-home before vcpkg install.")
endif()

set(ENV{CARGO_HOME} "${_cargo_home}")
# dylib needs symbols + .rustc metadata; strip=symbols would break it.
set(ENV{CARGO_PROFILE_RELEASE_STRIP} "debuginfo")

if(VCPKG_TARGET_IS_OSX)
    set(_lib_suffix ".dylib")
    set(_lib_prefix "lib")
else()
    set(_lib_suffix ".so")
    set(_lib_prefix "lib")
endif()

# Prepare wrapper crate; rewrite path dep to extracted upstream source.
# Reuse upstream lock so wrapper/upstream resolve identical dependency versions.
file(COPY "${CMAKE_CURRENT_LIST_DIR}/crate" DESTINATION "${CURRENT_BUILDTREES_DIR}")
file(RENAME "${CURRENT_BUILDTREES_DIR}/crate" "${_capi_dir}")
file(COPY_FILE "${SOURCE_PATH}/Cargo.lock" "${_capi_dir}/Cargo.lock")
set(_capi_toml "${_capi_dir}/Cargo.toml")
file(READ "${_capi_toml}" _capi_toml_content)
string(REPLACE "path = \"../libcfd/crates/libcfd\"" "path = \"${SOURCE_PATH}/crates/libcfd\"" _capi_toml_content "${_capi_toml_content}")
file(WRITE "${_capi_toml}" "${_capi_toml_content}")

# 1) wrapper cdylib: C ABI
set(ENV{CARGO_TARGET_DIR} "${_cargo_target_capi}")
message(STATUS "Building libcfd-rsc wrapper cdylib for ${_rust_target}")
vcpkg_execute_required_process(
    COMMAND "${CARGO_EXECUTABLE}" build -j1 --release --locked --target "${_rust_target}" --manifest-path "${_capi_toml}"
    WORKING_DIRECTORY "${_capi_dir}"
    LOGNAME "build-libcfd-rsc-cdylib-${TARGET_TRIPLET}"
)

set(_capi_built "${_cargo_target_capi}/${_rust_target}/release/${_lib_prefix}cfd_rsc${_lib_suffix}")
file(INSTALL "${_capi_built}" DESTINATION "${CURRENT_PACKAGES_DIR}/lib" RENAME "libcfd-rsc${_lib_suffix}")
if(VCPKG_TARGET_IS_LINUX)
    vcpkg_execute_required_process(
        COMMAND "${PATCHELF_EXECUTABLE}" --set-soname "libcfd-rsc${_lib_suffix}" "${CURRENT_PACKAGES_DIR}/lib/libcfd-rsc${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "patchelf-libcfd-rsc-${TARGET_TRIPLET}"
    )
elseif(VCPKG_TARGET_IS_OSX AND INSTALL_NAME_TOOL_EXECUTABLE)
    vcpkg_execute_required_process(
        COMMAND "${INSTALL_NAME_TOOL_EXECUTABLE}" -id "@rpath/libcfd-rsc${_lib_suffix}" "${CURRENT_PACKAGES_DIR}/lib/libcfd-rsc${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "install-name-libcfd-rsc-${TARGET_TRIPLET}"
    )
endif()

# 2) upstream dylib: Rust ABI
set(_upstream_manifest "${SOURCE_PATH}/crates/libcfd/Cargo.toml")
file(READ "${_upstream_manifest}" _upstream_manifest_orig)
file(WRITE "${_upstream_manifest}.vcpkg-orig" "${_upstream_manifest_orig}")
set(_upstream_manifest_dylib "${_upstream_manifest_orig}\n[lib]\ncrate-type = [\"dylib\"]\n")
file(WRITE "${_upstream_manifest}" "${_upstream_manifest_dylib}")

set(ENV{CARGO_TARGET_DIR} "${_cargo_target_dir}")
message(STATUS "Building libcfd-rsn upstream dylib for ${_rust_target}")
vcpkg_execute_required_process(
    COMMAND "${CARGO_EXECUTABLE}" build -j1 --release --target "${_rust_target}" -p libcfd --features axum-origin --manifest-path "${SOURCE_PATH}/Cargo.toml"
    WORKING_DIRECTORY "${SOURCE_PATH}"
    LOGNAME "build-libcfd-rsn-dylib-${TARGET_TRIPLET}"
)

set(_upstream_built "${_cargo_target_dir}/${_rust_target}/release/${_lib_prefix}libcfd${_lib_suffix}")
file(INSTALL "${_upstream_built}" DESTINATION "${CURRENT_PACKAGES_DIR}/lib" RENAME "libcfd-rsn${_lib_suffix}")
if(VCPKG_TARGET_IS_LINUX)
    vcpkg_execute_required_process(
        COMMAND "${PATCHELF_EXECUTABLE}" --set-soname "libcfd-rsn${_lib_suffix}" "${CURRENT_PACKAGES_DIR}/lib/libcfd-rsn${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "patchelf-libcfd-rsn-${TARGET_TRIPLET}"
    )
elseif(VCPKG_TARGET_IS_OSX AND INSTALL_NAME_TOOL_EXECUTABLE)
    vcpkg_execute_required_process(
        COMMAND "${INSTALL_NAME_TOOL_EXECUTABLE}" -id "@rpath/libcfd-rsn${_lib_suffix}" "${CURRENT_PACKAGES_DIR}/lib/libcfd-rsn${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "install-name-libcfd-rsn-${TARGET_TRIPLET}"
    )
endif()

# 3) restore manifest and build examples (need default rlib, not cdylib)
file(WRITE "${_upstream_manifest}" "${_upstream_manifest_orig}")
message(STATUS "Building libcfd examples for ${_rust_target}")
vcpkg_execute_required_process(
    COMMAND "${CARGO_EXECUTABLE}" build -j1 --release --target "${_rust_target}" -p libcfd --examples --features axum-origin --manifest-path "${SOURCE_PATH}/Cargo.toml"
    WORKING_DIRECTORY "${SOURCE_PATH}"
    LOGNAME "build-libcfd-examples-${TARGET_TRIPLET}"
)

set(_examples_dir "${_cargo_target_dir}/${_rust_target}/release/examples")
set(_tools_dir "${CURRENT_PACKAGES_DIR}/tools/${PORT}")
file(MAKE_DIRECTORY "${_tools_dir}")
foreach(_ex IN ITEMS quick_tunnel named_tunnel websocket_echo tcp_forward axum_router)
    set(_src "${_examples_dir}/${_ex}")
    if(VCPKG_TARGET_IS_WINDOWS)
        set(_src "${_src}.exe")
    endif()
    if(EXISTS "${_src}")
        string(REPLACE "_" "-" _dst_name "${_ex}")
        file(INSTALL "${_src}" DESTINATION "${_tools_dir}" RENAME "libcfd-${_dst_name}")
    else()
        message(WARNING "libcfd example not found: ${_src}")
    endif()
endforeach()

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
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/crate/libcfd-rsc.h" DESTINATION "${CURRENT_PACKAGES_DIR}/include")
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/crate/libcfd-rsc.pc" DESTINATION "${CURRENT_PACKAGES_DIR}/lib/pkgconfig")

# Strip C ABI lib and examples; keep Rust dylib metadata intact.
if(VCPKG_TARGET_IS_LINUX)
    vcpkg_execute_required_process(
        COMMAND strip --strip-unneeded "${CURRENT_PACKAGES_DIR}/lib/libcfd-rsc${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "strip-libcfd-rsc-${TARGET_TRIPLET}"
    )
    file(GLOB _tool_bins "${_tools_dir}/libcfd-*")
    foreach(_tb IN LISTS _tool_bins)
        execute_process(COMMAND strip --strip-unneeded "${_tb}")
    endforeach()
elseif(VCPKG_TARGET_IS_OSX)
    find_program(STRIP_EXECUTABLE NAMES strip)
    if(STRIP_EXECUTABLE)
        execute_process(COMMAND "${STRIP_EXECUTABLE}" -x "${CURRENT_PACKAGES_DIR}/lib/libcfd-rsc${_lib_suffix}")
        file(GLOB _tool_bins "${_tools_dir}/libcfd-*")
        foreach(_tb IN LISTS _tool_bins)
            execute_process(COMMAND "${STRIP_EXECUTABLE}" -x "${_tb}")
        endforeach()
    endif()
endif()

vcpkg_fixup_pkgconfig()
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
