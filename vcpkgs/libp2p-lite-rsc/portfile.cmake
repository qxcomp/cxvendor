set(VCPKG_BUILD_TYPE release)
set(VCPKG_POLICY_MISMATCHED_NUMBER_OF_BINARIES enabled)

# Builds libp2p-lite-rsc from the bundled crate source (no source download).
# The port copies crate/ -> crate-lite and applies the same "lite" transform
# as /mnt/sda5/aurci2/pkgrepos/libp2p-lite-rsc/PKGBUILD:
#   - remove QUIC feature / .with_quic() (tcp+dns only)
#   - rename p2p_rsc/l2p to p2p_lite_rsc/l2p_lite and libp2p-rsc to libp2p-lite-rsc
# Produces two shared libraries:
#   libp2p-lite-rsc.{so|dylib}  C ABI (cdylib)
#   libp2p-lite-rsn.{so|dylib}  Rust ABI (dylib, symbols/.rustc metadata kept)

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
    message(FATAL_ERROR "Unsupported platform for libp2p-lite-rsc")
endif()

set(_src_dir "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-src")
set(_cargo_home "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-cargo-home")
set(_cargo_target_dir "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-cargo-target")

set(_cargo_home_backup "$ENV{CARGO_HOME}")
set(_cargo_target_backup "$ENV{CARGO_TARGET_DIR}")

file(REMOVE_RECURSE "${_src_dir}" "${_cargo_home}" "${_cargo_target_dir}")
file(MAKE_DIRECTORY "${_cargo_home}")
file(COPY "${CMAKE_CURRENT_LIST_DIR}/crate" DESTINATION "${_src_dir}")
file(RENAME "${_src_dir}/crate" "${_src_dir}/crate-lite")

set(_crate_dir "${_src_dir}/crate-lite")
set(_cargo_toml "${_crate_dir}/Cargo.toml")
set(_lib_rs "${_crate_dir}/lib.rs")
set(_header "${_crate_dir}/libp2p-rsc.h")
set(_pc "${_crate_dir}/libp2p-rsc.pc")

# --- lite transform (keep in sync with reference PKGBUILD) ---
file(READ "${_cargo_toml}" _cargo_toml_content)
string(REPLACE "\"quic\", " "" _cargo_toml_content "${_cargo_toml_content}")
string(REPLACE "name = \"l2p\"" "name = \"l2p_lite\"" _cargo_toml_content "${_cargo_toml_content}")
string(REPLACE "name = \"p2p_rsc\"" "name = \"p2p_lite_rsc\"" _cargo_toml_content "${_cargo_toml_content}")
file(WRITE "${_cargo_toml}" "${_cargo_toml_content}")

file(READ "${_lib_rs}" _lib_rs_content)
# Remove the .with_quic() builder line (and its trailing newline).
string(REPLACE "        .with_quic()\n" "" _lib_rs_content "${_lib_rs_content}")
file(WRITE "${_lib_rs}" "${_lib_rs_content}")

foreach(_f IN ITEMS "${_header}" "${_pc}")
    file(READ "${_f}" _content)
    string(REPLACE "libp2p-rsc" "libp2p-lite-rsc" _content "${_content}")
    string(REPLACE "-lp2p-rsc" "-lp2p-lite-rsc" _content "${_content}")
    string(REPLACE "LIBP2P_RSC_H" "LIBP2P_LITE_RSC_H" _content "${_content}")
    file(WRITE "${_f}" "${_content}")
endforeach()
file(RENAME "${_header}" "${_crate_dir}/libp2p-lite-rsc.h")
file(RENAME "${_pc}" "${_crate_dir}/libp2p-lite-rsc.pc")

# Version from vcpkg.json (${VERSION}); inject into Cargo.toml / .pc
set(_pc_lite "${_crate_dir}/libp2p-lite-rsc.pc")
file(READ "${_cargo_toml}" _content)
string(REGEX REPLACE "\nversion = \"[^\"]*\"" "\nversion = \"${VERSION}\"" _content "${_content}")
file(WRITE "${_cargo_toml}" "${_content}")
file(READ "${_pc_lite}" _content)
string(REGEX REPLACE "\nVersion:[^\n]*" "\nVersion: ${VERSION}" _content "${_content}")
file(WRITE "${_pc_lite}" "${_content}")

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

set(_built "${_cargo_target_dir}/${_rust_target}/release/${_lib_prefix}p2p_lite_rsc${_lib_suffix}")

# 1) cdylib: C ABI
file(READ "${_cargo_toml}" _cargo_toml_content)
string(REGEX REPLACE "crate-type = \\[[^]]*\\]" "crate-type = [\"cdylib\"]" _cargo_toml_content "${_cargo_toml_content}")
file(WRITE "${_cargo_toml}" "${_cargo_toml_content}")

message(STATUS "Building libp2p-lite-rsc cdylib for ${_rust_target}")
vcpkg_execute_required_process(
    COMMAND "${CARGO_EXECUTABLE}" build -j1 --release --target "${_rust_target}" --manifest-path "${_cargo_toml}"
    WORKING_DIRECTORY "${_crate_dir}"
    LOGNAME "build-libp2p-lite-rsc-cdylib-${TARGET_TRIPLET}"
)

file(INSTALL "${_built}" DESTINATION "${CURRENT_PACKAGES_DIR}/lib" RENAME "libp2p-lite-rsc${_lib_suffix}")
if(VCPKG_TARGET_IS_LINUX)
    vcpkg_execute_required_process(
        COMMAND "${PATCHELF_EXECUTABLE}" --set-soname "libp2p-lite-rsc${_lib_suffix}" "${CURRENT_PACKAGES_DIR}/lib/libp2p-lite-rsc${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "patchelf-libp2p-lite-rsc-${TARGET_TRIPLET}"
    )
elseif(VCPKG_TARGET_IS_OSX AND INSTALL_NAME_TOOL_EXECUTABLE)
    vcpkg_execute_required_process(
        COMMAND "${INSTALL_NAME_TOOL_EXECUTABLE}" -id "@rpath/libp2p-lite-rsc${_lib_suffix}" "${CURRENT_PACKAGES_DIR}/lib/libp2p-lite-rsc${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "install-name-libp2p-lite-rsc-${TARGET_TRIPLET}"
    )
endif()

# 2) dylib: Rust ABI
file(READ "${_cargo_toml}" _cargo_toml_content)
string(REGEX REPLACE "crate-type = \\[[^]]*\\]" "crate-type = [\"dylib\"]" _cargo_toml_content "${_cargo_toml_content}")
file(WRITE "${_cargo_toml}" "${_cargo_toml_content}")

message(STATUS "Building libp2p-lite-rsn dylib for ${_rust_target}")
vcpkg_execute_required_process(
    COMMAND "${CARGO_EXECUTABLE}" build -j1 --release --target "${_rust_target}" --manifest-path "${_cargo_toml}"
    WORKING_DIRECTORY "${_crate_dir}"
    LOGNAME "build-libp2p-lite-rsn-dylib-${TARGET_TRIPLET}"
)

file(INSTALL "${_built}" DESTINATION "${CURRENT_PACKAGES_DIR}/lib" RENAME "libp2p-lite-rsn${_lib_suffix}")
if(VCPKG_TARGET_IS_LINUX)
    vcpkg_execute_required_process(
        COMMAND "${PATCHELF_EXECUTABLE}" --set-soname "libp2p-lite-rsn${_lib_suffix}" "${CURRENT_PACKAGES_DIR}/lib/libp2p-lite-rsn${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "patchelf-libp2p-lite-rsn-${TARGET_TRIPLET}"
    )
elseif(VCPKG_TARGET_IS_OSX AND INSTALL_NAME_TOOL_EXECUTABLE)
    vcpkg_execute_required_process(
        COMMAND "${INSTALL_NAME_TOOL_EXECUTABLE}" -id "@rpath/libp2p-lite-rsn${_lib_suffix}" "${CURRENT_PACKAGES_DIR}/lib/libp2p-lite-rsn${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "install-name-libp2p-lite-rsn-${TARGET_TRIPLET}"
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

# Install headers / pkg-config
file(INSTALL "${_crate_dir}/libp2p-lite-rsc.h" DESTINATION "${CURRENT_PACKAGES_DIR}/include")
file(INSTALL "${_crate_dir}/libp2p-lite-rsc.pc" DESTINATION "${CURRENT_PACKAGES_DIR}/lib/pkgconfig")

# Strip only the C ABI library; keep Rust dylib metadata intact.
if(VCPKG_TARGET_IS_LINUX)
    vcpkg_execute_required_process(
        COMMAND strip --strip-unneeded "${CURRENT_PACKAGES_DIR}/lib/libp2p-lite-rsc${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "strip-libp2p-lite-rsc-${TARGET_TRIPLET}"
    )
elseif(VCPKG_TARGET_IS_OSX)
    find_program(STRIP_EXECUTABLE NAMES strip)
    if(STRIP_EXECUTABLE)
        execute_process(COMMAND "${STRIP_EXECUTABLE}" -x "${CURRENT_PACKAGES_DIR}/lib/libp2p-lite-rsc${_lib_suffix}")
    endif()
endif()

vcpkg_fixup_pkgconfig()
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
vcpkg_install_copyright(FILE_LIST "${CMAKE_CURRENT_LIST_DIR}/LICENSE")
