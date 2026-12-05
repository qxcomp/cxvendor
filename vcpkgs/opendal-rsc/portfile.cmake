set(VCPKG_BUILD_TYPE release)
set(VCPKG_POLICY_MISMATCHED_NUMBER_OF_BINARIES enabled)

# Builds Apache OpenDAL C binding (libopendal_c) from upstream source.
# Follows /mnt/sda5/aurci2/pkgrepos/opendal-rsc/PKGBUILD:
#   - build in bindings/c (bypass CMake FetchContent/googletest/examples/tests)
#   - two passes: cdylib (C ABI) + dylib (Rust ABI)
#   - install libopendal_c + libopendal_c-rsn + opendal.h + opendal_c.pc
#
# SHA512: 按仓库惯例占位(本次不下载包)；首次 vcpkg install 会报出期望 hash，回填即可。
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO apache/opendal
    REF "v0.59.5"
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
    message(FATAL_ERROR "Unsupported platform for opendal-rsc")
endif()

set(_cargo_home "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-cargo-home")
set(_cargo_target_dir "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-cargo-target")
set(_cargo_home_backup "$ENV{CARGO_HOME}")
set(_cargo_target_backup "$ENV{CARGO_TARGET_DIR}")

file(REMOVE_RECURSE "${_cargo_home}" "${_cargo_target_dir}")
file(MAKE_DIRECTORY "${_cargo_home}")

set(ENV{CARGO_HOME} "${_cargo_home}")
set(ENV{CARGO_TARGET_DIR} "${_cargo_target_dir}")
# dylib needs symbols + .rustc metadata; strip=symbols would break it.
set(ENV{CARGO_PROFILE_RELEASE_STRIP} "debuginfo")

if(VCPKG_TARGET_IS_OSX)
    set(_lib_suffix ".dylib")
    set(_lib_prefix "lib")
else()
    set(_lib_suffix ".so")
    set(_lib_prefix "lib")
endif()

set(_c_dir "${SOURCE_PATH}/bindings/c")
set(_manifest "${_c_dir}/Cargo.toml")
file(READ "${_manifest}" _manifest_content)
string(FIND "${_manifest_content}" "crate-type" _has_crate_type)
if(_has_crate_type EQUAL -1)
    message(FATAL_ERROR "opendal: crate-type not found in ${_manifest}")
endif()

# Enabled OpenDAL services (keep in sync with reference PKGBUILD).
set(_features "opendal/services-memory,opendal/services-fs,opendal/services-github,opendal/services-sftp,opendal/services-webdav,opendal/services-http")

set(_built "${_cargo_target_dir}/${_rust_target}/release/${_lib_prefix}opendal_c${_lib_suffix}")

# 1) cdylib: C ABI
file(READ "${_manifest}" _manifest_content)
string(REGEX REPLACE "crate-type = \\[[^]]*\\]" "crate-type = [\"cdylib\"]" _manifest_content "${_manifest_content}")
file(WRITE "${_manifest}" "${_manifest_content}")

message(STATUS "Building opendal-c cdylib for ${_rust_target}")
vcpkg_execute_required_process(
    COMMAND "${CARGO_EXECUTABLE}" build -j1 --release --target "${_rust_target}" --manifest-path "${_manifest}" --features "${_features}"
    WORKING_DIRECTORY "${_c_dir}"
    LOGNAME "build-opendal-rsc-cdylib-${TARGET_TRIPLET}"
)

file(INSTALL "${_built}" DESTINATION "${CURRENT_PACKAGES_DIR}/lib" RENAME "libopendal_c${_lib_suffix}")
if(VCPKG_TARGET_IS_LINUX)
    vcpkg_execute_required_process(
        COMMAND "${PATCHELF_EXECUTABLE}" --set-soname "libopendal_c${_lib_suffix}" "${CURRENT_PACKAGES_DIR}/lib/libopendal_c${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "patchelf-opendal-rsc-${TARGET_TRIPLET}"
    )
elseif(VCPKG_TARGET_IS_OSX AND INSTALL_NAME_TOOL_EXECUTABLE)
    vcpkg_execute_required_process(
        COMMAND "${INSTALL_NAME_TOOL_EXECUTABLE}" -id "@rpath/libopendal_c${_lib_suffix}" "${CURRENT_PACKAGES_DIR}/lib/libopendal_c${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "install-name-opendal-rsc-${TARGET_TRIPLET}"
    )
endif()

# 2) dylib: Rust ABI
file(READ "${_manifest}" _manifest_content)
string(REGEX REPLACE "crate-type = \\[[^]]*\\]" "crate-type = [\"dylib\"]" _manifest_content "${_manifest_content}")
file(WRITE "${_manifest}" "${_manifest_content}")

message(STATUS "Building opendal-c-rsn dylib for ${_rust_target}")
vcpkg_execute_required_process(
    COMMAND "${CARGO_EXECUTABLE}" build -j1 --release --target "${_rust_target}" --manifest-path "${_manifest}" --features "${_features}"
    WORKING_DIRECTORY "${_c_dir}"
    LOGNAME "build-opendal-rsn-dylib-${TARGET_TRIPLET}"
)

file(INSTALL "${_built}" DESTINATION "${CURRENT_PACKAGES_DIR}/lib" RENAME "libopendal_c-rsn${_lib_suffix}")
if(VCPKG_TARGET_IS_LINUX)
    vcpkg_execute_required_process(
        COMMAND "${PATCHELF_EXECUTABLE}" --set-soname "libopendal_c-rsn${_lib_suffix}" "${CURRENT_PACKAGES_DIR}/lib/libopendal_c-rsn${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "patchelf-opendal-rsn-${TARGET_TRIPLET}"
    )
elseif(VCPKG_TARGET_IS_OSX AND INSTALL_NAME_TOOL_EXECUTABLE)
    vcpkg_execute_required_process(
        COMMAND "${INSTALL_NAME_TOOL_EXECUTABLE}" -id "@rpath/libopendal_c-rsn${_lib_suffix}" "${CURRENT_PACKAGES_DIR}/lib/libopendal_c-rsn${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "install-name-opendal-rsn-${TARGET_TRIPLET}"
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

# Install header
file(INSTALL "${_c_dir}/include/opendal.h" DESTINATION "${CURRENT_PACKAGES_DIR}/include")

# Generate pkg-config (upstream bindings/c CMake would do this; we bypass it).
file(MAKE_DIRECTORY "${CURRENT_PACKAGES_DIR}/lib/pkgconfig")
file(WRITE "${CURRENT_PACKAGES_DIR}/lib/pkgconfig/opendal_c.pc" "prefix=\${pcfiledir}/../..\nlibdir=\${prefix}/lib\nincludedir=\${prefix}/include\n\nName: opendal_c\nDescription: Apache OpenDAL C binding\nVersion: ${VERSION}\nLibs: -L\${libdir} -lopendal_c\nCflags: -I\${includedir}\n")

# Strip only C ABI lib; keep Rust dylib metadata intact.
if(VCPKG_TARGET_IS_LINUX)
    vcpkg_execute_required_process(
        COMMAND strip --strip-unneeded "${CURRENT_PACKAGES_DIR}/lib/libopendal_c${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "strip-opendal-rsc-${TARGET_TRIPLET}"
    )
elseif(VCPKG_TARGET_IS_OSX)
    find_program(STRIP_EXECUTABLE NAMES strip)
    if(STRIP_EXECUTABLE)
        execute_process(COMMAND "${STRIP_EXECUTABLE}" -x "${CURRENT_PACKAGES_DIR}/lib/libopendal_c${_lib_suffix}")
    endif()
endif()

vcpkg_fixup_pkgconfig()
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
