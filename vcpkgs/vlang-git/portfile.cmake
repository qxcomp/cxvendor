set(VCPKG_BUILD_TYPE release)
set(VCPKG_POLICY_EMPTY_INCLUDE_FOLDER enabled)
set(VCPKG_POLICY_MISMATCHED_NUMBER_OF_BINARIES enabled)
set(VCPKG_POLICY_ALLOW_EMPTY_FOLDERS enabled)
# A git checkout can contain generated files with absolute paths (e.g. tooling
# metadata). Those paths are not consumed by dependents of this host tool.
set(VCPKG_POLICY_SKIP_ABSOLUTE_PATHS_CHECK enabled)

# The compiler is built for the host, so a cross-target triplet would install
# an unusable v binary. A different linkage suffix with the same OS/arch is OK.
set(_VLANG_HOST_ARCH "")
if(HOST_TRIPLET MATCHES "^arm64")
    set(_VLANG_HOST_ARCH "arm64")
elseif(HOST_TRIPLET MATCHES "^x64")
    set(_VLANG_HOST_ARCH "x64")
endif()
set(_VLANG_TARGET_OS "")
if(VCPKG_TARGET_IS_LINUX)
    set(_VLANG_TARGET_OS "linux")
elseif(VCPKG_TARGET_IS_OSX)
    set(_VLANG_TARGET_OS "osx")
elseif(VCPKG_TARGET_IS_WINDOWS)
    set(_VLANG_TARGET_OS "windows")
endif()
set(_VLANG_HOST_OS "")
if(VCPKG_HOST_IS_LINUX)
    set(_VLANG_HOST_OS "linux")
elseif(VCPKG_HOST_IS_OSX)
    set(_VLANG_HOST_OS "osx")
elseif(VCPKG_HOST_IS_WINDOWS)
    set(_VLANG_HOST_OS "windows")
endif()
if(NOT _VLANG_TARGET_OS)
    message(FATAL_ERROR "vlang-git: unsupported target '${TARGET_TRIPLET}'")
endif()
if(_VLANG_HOST_OS AND NOT _VLANG_HOST_OS STREQUAL _VLANG_TARGET_OS)
    message(FATAL_ERROR
        "vlang-git builds a host compiler; target OS '${_VLANG_TARGET_OS}' does not "
        "match host OS '${_VLANG_HOST_OS}'"
    )
endif()
if(_VLANG_HOST_ARCH AND NOT _VLANG_HOST_ARCH STREQUAL VCPKG_TARGET_ARCHITECTURE)
    message(FATAL_ERROR
        "vlang-git builds a host compiler; target architecture "
        "'${VCPKG_TARGET_ARCHITECTURE}' does not match host architecture "
        "'${_VLANG_HOST_ARCH}'"
    )
endif()

# git is still required: the upstream build scripts clone vc/ and tccbin/.
find_program(_VLANG_GIT NAMES git REQUIRED)
get_filename_component(_VLANG_GIT_DIR "${_VLANG_GIT}" DIRECTORY)
vcpkg_add_to_path(PREPEND "${_VLANG_GIT_DIR}")

# Fetch the moving master tarball directly. vcpkg's download helper needs an
# immutable SHA512, so use file(DOWNLOAD) and validate the extracted layout
# instead. The extracted source has no usable git history.
# GitHub access uses the same proxy prefix as the other ports in this overlay.
set(_VLANG_GH_PROXY "https://gh-proxy.com/https://github.com")
set(_VLANG_URL "${_VLANG_GH_PROXY}/vlang/v/archive/refs/heads/master.tar.gz")
set(_VLANG_VC_URL "${_VLANG_GH_PROXY}/vlang/vc")
set(_VLANG_TCC_URL "${_VLANG_GH_PROXY}/vlang/tccbin")
set(_VLANG_LEGACY_URL "${_VLANG_GH_PROXY}/macports/macports-legacy-support")

# Resolve the master commit separately: V embeds @VCURRENTHASH from the vroot
# .git during self-build, and master.tar.gz itself contains no commit id.
set(_VLANG_COMMIT_API_URL "https://gh-proxy.com/https://api.github.com/repos/vlang/v/commits/master")
message(STATUS "vlang-git: querying ${_VLANG_COMMIT_API_URL}")
set(_VLANG_COMMIT_JSON "${CURRENT_BUILDTREES_DIR}/downloads/vlang-master-commit-${TARGET_TRIPLET}.json")
file(REMOVE "${_VLANG_COMMIT_JSON}")
file(DOWNLOAD
    "${_VLANG_COMMIT_API_URL}"
    "${_VLANG_COMMIT_JSON}"
    TLS_VERIFY ON
    STATUS _VLANG_COMMIT_STATUS
    SHOW_PROGRESS
)
list(GET _VLANG_COMMIT_STATUS 0 _VLANG_COMMIT_CODE)
list(GET _VLANG_COMMIT_STATUS 1 _VLANG_COMMIT_MESSAGE)
if(NOT _VLANG_COMMIT_CODE EQUAL 0)
    message(FATAL_ERROR "vlang-git: failed to query master commit: ${_VLANG_COMMIT_MESSAGE}")
endif()
file(READ "${_VLANG_COMMIT_JSON}" _VLANG_COMMIT_JSON_TEXT)
string(REGEX MATCH "\"sha\" *: *\"([0-9a-f]+)\"" _VLANG_SHA_MATCH "${_VLANG_COMMIT_JSON_TEXT}")
set(_VLANG_SHA "${CMAKE_MATCH_1}")
string(LENGTH "${_VLANG_SHA}" _VLANG_SHA_LENGTH)
if(NOT _VLANG_SHA_LENGTH EQUAL 40)
    message(FATAL_ERROR "vlang-git: could not parse a 40-character master SHA from ${_VLANG_COMMIT_API_URL}")
endif()
string(SUBSTRING "${_VLANG_SHA}" 0 7 _VLANG_SHORT_SHA)
message(STATUS "vlang-git: master ${_VLANG_SHA}")

message(STATUS "vlang-git: downloading ${_VLANG_URL}")
# The upstream build scripts clone these bootstrap repos with git; echo their
# URLs so the log shows every source location used by the build.
foreach(_VLANG_BOOTSTRAP_URL IN ITEMS "${_VLANG_VC_URL}" "${_VLANG_TCC_URL}")
    message(STATUS "vlang-git: git clone ${_VLANG_BOOTSTRAP_URL}")
endforeach()
if(VCPKG_TARGET_IS_OSX)
    message(STATUS "vlang-git: git clone ${_VLANG_LEGACY_URL} (if needed)")
endif()
set(_VLANG_ARCHIVE "${CURRENT_BUILDTREES_DIR}/downloads/vlang-master-${TARGET_TRIPLET}.tar.gz")
get_filename_component(_VLANG_ARCHIVE_DIR "${_VLANG_ARCHIVE}" DIRECTORY)
file(MAKE_DIRECTORY "${_VLANG_ARCHIVE_DIR}")
file(REMOVE "${_VLANG_ARCHIVE}")
file(DOWNLOAD
    "${_VLANG_URL}"
    "${_VLANG_ARCHIVE}"
    TLS_VERIFY ON
    STATUS _VLANG_DOWNLOAD_STATUS
    SHOW_PROGRESS
)
list(GET _VLANG_DOWNLOAD_STATUS 0 _VLANG_DOWNLOAD_CODE)
list(GET _VLANG_DOWNLOAD_STATUS 1 _VLANG_DOWNLOAD_MESSAGE)
if(NOT _VLANG_DOWNLOAD_CODE EQUAL 0)
    message(FATAL_ERROR "vlang-git: failed to download master.tar.gz: ${_VLANG_DOWNLOAD_MESSAGE}")
endif()

vcpkg_extract_source_archive_ex(
    OUT_SOURCE_PATH _VLANG_SRC
    ARCHIVE "${_VLANG_ARCHIVE}"
)
if(NOT EXISTS "${_VLANG_SRC}/LICENSE")
    message(FATAL_ERROR "vlang-git: unexpected upstream layout: LICENSE not found in ${_VLANG_SRC}")
endif()

# V derives @VCURRENTHASH from util.githash(vroot) while self-building cmd/v.
# A metadata-only .git/HEAD is enough for that lookup. This is deliberately not
# a usable git repository; no objects, config or refs are written.
file(MAKE_DIRECTORY "${_VLANG_SRC}/.git")
file(WRITE "${_VLANG_SRC}/.git/HEAD" "${_VLANG_SHA}\n")

# Upstream clones the vc/ and tccbin/ bootstrap repos with a blobless but
# full-history clone. Make those shallow as well without changing the URLs or
# branch selection logic in the build scripts.
function(_vlang_shallow_clone_script _script)
    if(NOT EXISTS "${_script}")
        return()
    endif()
    file(READ "${_script}" _vlang_script_text)
    string(REPLACE "clone --filter=blob:none" "clone --filter=blob:none --depth=1"
        _vlang_script_text "${_vlang_script_text}")
    file(WRITE "${_script}" "${_vlang_script_text}")
endfunction()
_vlang_shallow_clone_script("${_VLANG_SRC}/GNUmakefile")
_vlang_shallow_clone_script("${_VLANG_SRC}/makev.bat")

set(_VLANG_ENV "GIT_TERMINAL_PROMPT=0")

if(VCPKG_TARGET_IS_WINDOWS)
    # makev.bat clones the vc bootstrap and TCC bundle itself, and selects
    # TCC/Clang/GCC/MSVC. PowerShell is required by its compatibility steps.
    if(NOT EXISTS "${_VLANG_SRC}/makev.bat")
        message(FATAL_ERROR "vlang-git: unexpected upstream layout: makev.bat not found")
    endif()
    find_program(_VLANG_POWERSHELL NAMES powershell)
    if(NOT _VLANG_POWERSHELL)
        message(FATAL_ERROR "vlang-git: makev.bat requires Windows PowerShell")
    endif()
    find_program(_VLANG_CMD NAMES cmd)
    if(NOT _VLANG_CMD)
        set(_VLANG_CMD "$ENV{SystemRoot}/System32/cmd.exe")
    endif()
    if(NOT EXISTS "${_VLANG_CMD}")
        message(FATAL_ERROR "vlang-git: cmd.exe was not found")
    endif()
    # makev.bat honours VC_GIT / TCC_GIT for the bootstrap clones.
    list(APPEND _VLANG_ENV
        "VC_GIT=${_VLANG_VC_URL}"
        "TCC_GIT=${_VLANG_TCC_URL}"
        "MAKEFLAGS=-j1"
    )
    vcpkg_execute_required_process(
        COMMAND "${CMAKE_COMMAND}" -E env ${_VLANG_ENV}
            "${_VLANG_CMD}" /c makev.bat
        WORKING_DIRECTORY "${_VLANG_SRC}"
        LOGNAME build-vlang-git-${TARGET_TRIPLET}
    )
    set(_VLANG_EXE "${_VLANG_SRC}/v.exe")
else()
    # GNUmakefile handles the vc bootstrap, TCC bundle and platform flags.
    # Keep its scratch directory inside buildtrees instead of /tmp.
    if(NOT EXISTS "${_VLANG_SRC}/GNUmakefile")
        message(FATAL_ERROR "vlang-git: unexpected upstream layout: GNUmakefile not found")
    endif()
    find_program(_VLANG_MAKE NAMES make gmake REQUIRED)
    find_program(_VLANG_CC NAMES cc gcc clang REQUIRED)
    set(_VLANG_TMP "${CURRENT_BUILDTREES_DIR}/vlang-tmp-${TARGET_TRIPLET}")
    file(MAKE_DIRECTORY "${_VLANG_TMP}")
    list(APPEND _VLANG_ENV "TMPDIR=${_VLANG_TMP}")
    vcpkg_execute_required_process(
        COMMAND "${CMAKE_COMMAND}" -E env ${_VLANG_ENV}
            "${_VLANG_MAKE}" -j1 -f GNUmakefile "GIT=${_VLANG_GIT}" "CC=${_VLANG_CC}"
                "VCREPO=${_VLANG_VC_URL}" "TCCREPO=${_VLANG_TCC_URL}"
                "LEGACYREPO=${_VLANG_LEGACY_URL}"
        WORKING_DIRECTORY "${_VLANG_SRC}"
        LOGNAME build-vlang-git-${TARGET_TRIPLET}
    )
    set(_VLANG_EXE "${_VLANG_SRC}/v")
endif()

if(NOT EXISTS "${_VLANG_EXE}")
    message(FATAL_ERROR "vlang-git: expected compiler was not produced: ${_VLANG_EXE}")
endif()
execute_process(
    COMMAND "${_VLANG_EXE}" version
    WORKING_DIRECTORY "${_VLANG_SRC}"
    RESULT_VARIABLE _VLANG_VERSION_RC
    OUTPUT_VARIABLE _VLANG_VERSION_OUT
    ERROR_VARIABLE _VLANG_VERSION_ERR
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
if(NOT _VLANG_VERSION_RC EQUAL 0)
    message(FATAL_ERROR "vlang-git: v version failed: ${_VLANG_VERSION_ERR}")
endif()
if(NOT _VLANG_VERSION_OUT MATCHES "${_VLANG_SHORT_SHA}")
    message(FATAL_ERROR
        "vlang-git: v version did not contain master hash ${_VLANG_SHORT_SHA}: "
        "${_VLANG_VERSION_OUT}"
    )
endif()
message(STATUS "vlang-git: built ${_VLANG_VERSION_OUT}")

# V leaves the C backend scratch directory of a self-build beside the output
# (.<binary>.v3cc.<token>, e.g. .v2.v3cc.* and .v.v3cc.*). It is only useful
# for -cg source-level debugging of the generated C, so drop it before install.
file(GLOB _VLANG_V3CC_DIRS LIST_DIRECTORIES true "${_VLANG_SRC}/.*.v3cc.*")
foreach(_VLANG_V3CC_DIR IN LISTS _VLANG_V3CC_DIRS)
    if(IS_DIRECTORY "${_VLANG_V3CC_DIR}")
        message(STATUS "vlang-git: removing ${_VLANG_V3CC_DIR}")
        file(REMOVE_RECURSE "${_VLANG_V3CC_DIR}")
    endif()
endforeach()

# vroot must be the directory containing the compiler. Keep the upstream
# bootstrap trees (vc/ and thirdparty/tcc/) and the metadata-only .git/HEAD.
set(_VLANG_TOOLS "${CURRENT_PACKAGES_DIR}/tools/vlang-git")
file(MAKE_DIRECTORY "${_VLANG_TOOLS}")
file(COPY "${_VLANG_SRC}/" DESTINATION "${_VLANG_TOOLS}")
if(NOT VCPKG_TARGET_IS_WINDOWS)
    file(CHMOD "${_VLANG_TOOLS}/v"
        PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE
                    GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE
    )
endif()

vcpkg_install_copyright(FILE_LIST "${_VLANG_SRC}/LICENSE")
file(INSTALL
    "${CMAKE_CURRENT_LIST_DIR}/usage"
    DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}"
)
