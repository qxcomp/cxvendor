set(VCPKG_BUILD_TYPE release)

vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO go-telegram/bot
    REF "v${VERSION}"
    SHA512 0
    HEAD_REF master
    GITHUB_HOST "https://gh-proxy.com/https://github.com"
)

vcpkg_check_linkage(ONLY_DYNAMIC_LIBRARY)

find_program(GO_EXECUTABLE NAMES go REQUIRED)

# go-telegram/bot only has an internal getUpdates loop. Add a package-internal
# raw getUpdates entry point so the C ABI can expose long polling.
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/patch/export_get_updates.go"
     DESTINATION "${SOURCE_PATH}"
     RENAME "zz_vcpkg_export_get_updates.go")

set(_goc_src "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-goc-src")
set(_goc_out "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-goc-out")
set(_gopath "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-gopath")
set(_gocache "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-gocache")
file(REMOVE_RECURSE "${_goc_src}" "${_goc_out}" "${_gopath}" "${_gocache}")
file(COPY "${CMAKE_CURRENT_LIST_DIR}/goc" DESTINATION "${_goc_src}")
file(MAKE_DIRECTORY "${_goc_out}" "${_gopath}" "${_gocache}")

# The bundled wrapper is its own module; point its replace at the patched
# upstream checkout instead of a sibling source tree.
set(_gomod "${_goc_src}/goc/go.mod")
file(READ "${_gomod}" _gomod_content)
string(REPLACE "=> ../bot" "=> ${SOURCE_PATH}" _gomod_content "${_gomod_content}")
file(WRITE "${_gomod}" "${_gomod_content}")

if(VCPKG_TARGET_IS_LINUX)
    set(_lib_suffix ".so")
elseif(VCPKG_TARGET_IS_OSX)
    set(_lib_suffix ".dylib")
else()
    message(FATAL_ERROR "Unsupported platform for tgbot-goc")
endif()

if(VCPKG_TARGET_ARCHITECTURE STREQUAL "x64")
    set(ENV{GOARCH} "amd64")
elseif(VCPKG_TARGET_ARCHITECTURE STREQUAL "arm64")
    set(ENV{GOARCH} "arm64")
    if(VCPKG_TARGET_IS_LINUX)
        find_program(_aarch64_linux_gcc NAMES aarch64-linux-gnu-gcc REQUIRED)
        set(ENV{CC} "${_aarch64_linux_gcc}")
    endif()
else()
    message(FATAL_ERROR "Unsupported architecture for tgbot-goc: ${VCPKG_TARGET_ARCHITECTURE}")
endif()

set(ENV{CGO_ENABLED} "1")
set(ENV{GO111MODULE} "on")
set(ENV{GOFLAGS} "-mod=mod")
set(ENV{GOPROXY} "off")
set(ENV{GOTOOLCHAIN} "local")
set(ENV{GOPATH} "${_gopath}")
set(ENV{GOCACHE} "${_gocache}")

message(STATUS "Building tgbot-goc for ${VCPKG_TARGET_ARCHITECTURE}")
vcpkg_execute_required_process(
    COMMAND "${GO_EXECUTABLE}" build -buildmode=c-shared -trimpath
            -o "${_goc_out}/libtgbot-goc${_lib_suffix}" .
    WORKING_DIRECTORY "${_goc_src}/goc"
    LOGNAME "build-tgbot-goc-${TARGET_TRIPLET}"
)

file(INSTALL "${_goc_out}/libtgbot-goc${_lib_suffix}"
     DESTINATION "${CURRENT_PACKAGES_DIR}/lib")

if(VCPKG_TARGET_IS_LINUX)
    find_program(PATCHELF_EXECUTABLE NAMES patchelf REQUIRED)
    vcpkg_execute_required_process(
        COMMAND "${PATCHELF_EXECUTABLE}" --set-soname "libtgbot-goc${_lib_suffix}"
                "${CURRENT_PACKAGES_DIR}/lib/libtgbot-goc${_lib_suffix}"
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "patchelf-tgbot-goc-${TARGET_TRIPLET}"
    )
elseif(VCPKG_TARGET_IS_OSX)
    find_program(INSTALL_NAME_TOOL_EXECUTABLE NAMES install_name_tool)
    if(INSTALL_NAME_TOOL_EXECUTABLE)
        vcpkg_execute_required_process(
            COMMAND "${INSTALL_NAME_TOOL_EXECUTABLE}" -id "@rpath/libtgbot-goc${_lib_suffix}"
                    "${CURRENT_PACKAGES_DIR}/lib/libtgbot-goc${_lib_suffix}"
            WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
            LOGNAME "install-name-tgbot-goc-${TARGET_TRIPLET}"
        )
    endif()
endif()

file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/goc/tgbot-goc.h"
     DESTINATION "${CURRENT_PACKAGES_DIR}/include")
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/goc/tgbot-goc.pc"
     DESTINATION "${CURRENT_PACKAGES_DIR}/lib/pkgconfig")

set(_pc "${CURRENT_PACKAGES_DIR}/lib/pkgconfig/tgbot-goc.pc")
file(READ "${_pc}" _pc_content)
string(REGEX REPLACE "\nVersion:[^\n]*" "\nVersion: ${VERSION}" _pc_content "${_pc_content}")
file(WRITE "${_pc}" "${_pc_content}")

vcpkg_fixup_pkgconfig()

file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
