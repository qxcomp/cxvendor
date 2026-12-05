set(VCPKG_BUILD_TYPE release)
set(VCPKG_POLICY_EMPTY_INCLUDE_FOLDER enabled)
set(VCPKG_POLICY_MISMATCHED_NUMBER_OF_BINARIES enabled)

# Upstream has no tagged release for this revision; pin the master commit.
# FETCH_REF is needed because GitHub does not advertise arbitrary commit SHAs.
set(_HORCRUX_REF "5e848abcca49a7ad359f5a24ef4ca7e0eda80889")

vcpkg_from_git(
    OUT_SOURCE_PATH SOURCE_PATH
    URL "https://gh-proxy.com/https://github.com/jesseduffield/horcrux.git"
    REF "${_HORCRUX_REF}"
    FETCH_REF master
    HEAD_REF master
)

find_program(_HORCRUX_GO NAMES go REQUIRED)
execute_process(
    COMMAND "${_HORCRUX_GO}" version
    OUTPUT_VARIABLE _HORCRUX_GO_VERSION
    OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE _HORCRUX_GO_RESULT
)
if(NOT _HORCRUX_GO_RESULT EQUAL 0)
    message(FATAL_ERROR "horcrux: unable to run the Go compiler")
endif()

set(_HORCRUX_GOOS "")
set(_HORCRUX_GOARCH "")
if(VCPKG_TARGET_IS_LINUX)
    set(_HORCRUX_GOOS "linux")
elseif(VCPKG_TARGET_IS_OSX)
    set(_HORCRUX_GOOS "darwin")
elseif(VCPKG_TARGET_IS_WINDOWS)
    set(_HORCRUX_GOOS "windows")
endif()

if(VCPKG_TARGET_ARCHITECTURE STREQUAL "x64")
    set(_HORCRUX_GOARCH "amd64")
elseif(VCPKG_TARGET_ARCHITECTURE STREQUAL "arm64")
    set(_HORCRUX_GOARCH "arm64")
endif()

if(_HORCRUX_GOOS STREQUAL "" OR _HORCRUX_GOARCH STREQUAL "")
    message(FATAL_ERROR
        "horcrux: unsupported target '${TARGET_TRIPLET}' "
        "(${VCPKG_TARGET_ARCHITECTURE}); expected linux/osx/windows x64 or arm64"
    )
endif()

set(_HORCRUX_EXE_SUFFIX "")
if(VCPKG_TARGET_IS_WINDOWS)
    set(_HORCRUX_EXE_SUFFIX ".exe")
endif()

set(_HORCRUX_BUILD_DIR "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-rel")
set(_HORCRUX_BINARY "${_HORCRUX_BUILD_DIR}/horcrux${_HORCRUX_EXE_SUFFIX}")
set(_HORCRUX_CACHE "${CURRENT_BUILDTREES_DIR}/go-cache")
set(_HORCRUX_MODCACHE "${CURRENT_BUILDTREES_DIR}/go-mod-cache")
file(MAKE_DIRECTORY "${_HORCRUX_BUILD_DIR}" "${_HORCRUX_CACHE}" "${_HORCRUX_MODCACHE}")

# go.mod has no requirements, so the build must not need the network.
set(_HORCRUX_ENV
    CGO_ENABLED=0
    GOTOOLCHAIN=local
    GOWORK=off
    GO111MODULE=on
    GOFLAGS=-mod=mod
    GOPROXY=off
    GOCACHE=${_HORCRUX_CACHE}
    GOMODCACHE=${_HORCRUX_MODCACHE}
    GOOS=${_HORCRUX_GOOS}
    GOARCH=${_HORCRUX_GOARCH}
)

execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env ${_HORCRUX_ENV}
        "${_HORCRUX_GO}" build -p 1 -o "${_HORCRUX_BINARY}" .
    WORKING_DIRECTORY "${SOURCE_PATH}"
    RESULT_VARIABLE _HORCRUX_BUILD_RESULT
)
if(NOT _HORCRUX_BUILD_RESULT EQUAL 0)
    message(FATAL_ERROR "horcrux: Go build failed for ${_HORCRUX_GOOS}/${_HORCRUX_GOARCH}")
endif()
if(NOT EXISTS "${_HORCRUX_BINARY}")
    message(FATAL_ERROR "horcrux: expected binary was not produced: ${_HORCRUX_BINARY}")
endif()

set(_HORCRUX_TOOLS "${CURRENT_PACKAGES_DIR}/tools/horcrux")
file(MAKE_DIRECTORY "${_HORCRUX_TOOLS}")
if(VCPKG_TARGET_IS_WINDOWS)
    file(INSTALL "${_HORCRUX_BINARY}" DESTINATION "${_HORCRUX_TOOLS}")
else()
    file(INSTALL
        "${_HORCRUX_BINARY}"
        DESTINATION "${_HORCRUX_TOOLS}"
        FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE
    )
endif()

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
file(INSTALL
    "${CMAKE_CURRENT_LIST_DIR}/usage"
    DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}"
)
