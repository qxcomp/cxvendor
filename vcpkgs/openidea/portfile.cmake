set(VCPKG_BUILD_TYPE release)
set(VCPKG_POLICY_EMPTY_PACKAGE enabled)
# Prebuilt AppImages and .app bundles are self-contained tools; vcpkg must not
# rewrite their embedded RPATHs or invalidate their existing signatures.
set(VCPKG_FIXUP_ELF_RPATH OFF)
set(VCPKG_FIXUP_MACHO_RPATH OFF)

# OpenIDEA is a Tauri GUI application, not a C/C++ library. It is installed
# under tools/openidea/; there are no headers or CMake targets.
set(_OI_VERSION "0.1.55")
set(_OI_RELEASE "https://gh-proxy.com/https://github.com/l0ng-ai/openidea/releases/download/v${_OI_VERSION}")
set(_OI_RAW "https://gh-proxy.com/https://raw.githubusercontent.com/l0ng-ai/openidea/v${_OI_VERSION}")

# LICENSE is shared by all three branches. SHA512 measured from the raw URL.
set(_OI_LICENSE_SHA512 "98f6b79b778f7b0a15415bd750c3a8a097d650511cb4ec8115188e115c47053fe700f578895c097051c9bc3dfb6197c2b13a15de203273e1a3218884f86e90e8")
vcpkg_download_distfile(
    OI_LICENSE
    URLS "${_OI_RAW}/LICENSE"
    FILENAME "openidea-${_OI_VERSION}-LICENSE"
    SHA512 "${_OI_LICENSE_SHA512}"
)

# vcpkg_download_distfile only verifies SHA512; upstream publishes SHA256
# digests through the GitHub release API, so check those explicitly instead.
function(_openidea_download_asset _out_var _filename _sha256)
    vcpkg_download_distfile(_asset
        URLS "${_OI_RELEASE}/${_filename}"
        FILENAME "openidea-${_OI_VERSION}-${_filename}"
        SKIP_SHA512
    )
    file(SHA256 "${_asset}" _actual_sha256)
    if(NOT _actual_sha256 STREQUAL "${_sha256}")
        message(FATAL_ERROR "openidea: SHA256 mismatch for ${_filename}: ${_actual_sha256}")
    endif()
    set(${_out_var} "${_asset}" PARENT_SCOPE)
endfunction()

function(_openidea_sign_app _app)
    execute_process(
        COMMAND /usr/bin/codesign --force --deep --sign - "${_app}"
        RESULT_VARIABLE _sign_result
    )
    if(NOT _sign_result EQUAL 0)
        message(FATAL_ERROR "openidea: ad-hoc codesign failed for ${_app}")
    endif()
    execute_process(
        COMMAND /usr/bin/codesign --verify --deep --strict "${_app}"
        RESULT_VARIABLE _verify_result
    )
    if(NOT _verify_result EQUAL 0)
        message(FATAL_ERROR "openidea: signature verification failed for ${_app}")
    endif()
endfunction()

set(_OI_TOOLS "${CURRENT_PACKAGES_DIR}/tools/openidea")
file(MAKE_DIRECTORY "${_OI_TOOLS}")

if(VCPKG_TARGET_IS_LINUX)
    string(REGEX MATCH "^[^-]+" _host_arch "${HOST_TRIPLET}")
    if(NOT VCPKG_HOST_IS_LINUX OR NOT "${_host_arch}" STREQUAL "${VCPKG_TARGET_ARCHITECTURE}")
        message(FATAL_ERROR "openidea: Linux builds must be native; cross-compilation is not supported")
    endif()

    if(VCPKG_TARGET_ARCHITECTURE STREQUAL "x64")
        set(_APPIMAGE_SHA256 "8bbeb3c29eb00d6bbce37dd58fd56e4e36e07303ee8658a1116a90aa26a832c4")
        _openidea_download_asset(_APPIMAGE "OpenIDEA_${_OI_VERSION}_amd64.AppImage" "${_APPIMAGE_SHA256}")
    elseif(VCPKG_TARGET_ARCHITECTURE STREQUAL "arm64")
        set(_APPIMAGE_SHA256 "838adcee3f186dcb39c99d5ebaf7cb0b807d04807e4830a6e7d7de9eeedfbecb")
        _openidea_download_asset(_APPIMAGE "OpenIDEA_${_OI_VERSION}_aarch64.AppImage" "${_APPIMAGE_SHA256}")
    else()
        message(FATAL_ERROR "openidea: unsupported Linux architecture: ${VCPKG_TARGET_ARCHITECTURE}")
    endif()

    file(INSTALL
        "${_APPIMAGE}"
        DESTINATION "${_OI_TOOLS}"
        RENAME "OpenIDEA.AppImage"
        FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE
    )

elseif(VCPKG_TARGET_IS_OSX)
    string(REGEX MATCH "^[^-]+" _host_arch "${HOST_TRIPLET}")
    if(NOT VCPKG_HOST_IS_OSX OR NOT "${_host_arch}" STREQUAL "${VCPKG_TARGET_ARCHITECTURE}")
        message(FATAL_ERROR "openidea: macOS builds must be native; cross-compilation is not supported")
    endif()

    if(VCPKG_TARGET_ARCHITECTURE STREQUAL "x64")
        set(_APP_TAR_SHA256 "3a0385a5ea6ce823f6be717ea2b9dff54bf7ff2d875f09493926c61fb294205d")
        _openidea_download_asset(_APP_TAR "OpenIDEA_x64.app.tar.gz" "${_APP_TAR_SHA256}")
    elseif(VCPKG_TARGET_ARCHITECTURE STREQUAL "arm64")
        set(_APP_TAR_SHA256 "d7524fdc1fcda5f04b5815b6adfbfd0cfe11b3ad5d949dc34c92e771e0522447")
        _openidea_download_asset(_APP_TAR "OpenIDEA_aarch64.app.tar.gz" "${_APP_TAR_SHA256}")
    else()
        message(FATAL_ERROR "openidea: unsupported macOS architecture: ${VCPKG_TARGET_ARCHITECTURE}")
    endif()

    set(_extract_root "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-rel/app-extract")
    file(REMOVE_RECURSE "${_extract_root}")
    file(MAKE_DIRECTORY "${_extract_root}")
    vcpkg_execute_in_download_mode(
        COMMAND "${CMAKE_COMMAND}" -E tar xzf "${_APP_TAR}"
        WORKING_DIRECTORY "${_extract_root}"
    )
    set(_src_app "${_extract_root}/OpenIDEA.app")
    if(NOT IS_DIRECTORY "${_src_app}")
        message(FATAL_ERROR "openidea: expected app bundle was not found: ${_src_app}")
    endif()

    file(COPY "${_src_app}" DESTINATION "${_OI_TOOLS}")
    # CMake's file(COPY) drops the metadata sealed by the signature; the copied
    # app is then SIGKILLed at launch. Re-sign the installed copy.
    _openidea_sign_app("${_OI_TOOLS}/OpenIDEA.app")

elseif(VCPKG_TARGET_IS_WINDOWS)
    string(REGEX MATCH "^[^-]+" _host_arch "${HOST_TRIPLET}")
    if(NOT VCPKG_HOST_IS_WINDOWS OR NOT "${_host_arch}" STREQUAL "${VCPKG_TARGET_ARCHITECTURE}")
        message(FATAL_ERROR "openidea: Windows builds must be native; cross-compilation is not supported")
    endif()

    if(VCPKG_TARGET_ARCHITECTURE STREQUAL "x64")
        set(_PORTABLE_SHA256 "059693dcb76855c5b929319a13770843e37a0ab6d0e527ec2b161cb8dc241670")
        _openidea_download_asset(_PORTABLE "OpenIDEA_${_OI_VERSION}_windows_x64_portable.zip" "${_PORTABLE_SHA256}")
    elseif(VCPKG_TARGET_ARCHITECTURE STREQUAL "arm64")
        set(_PORTABLE_SHA256 "a1e125805f34fbc94ad95fcc2cb4c2ac97cffa8cfeb520ad06eea0f8d13db373")
        _openidea_download_asset(_PORTABLE "OpenIDEA_${_OI_VERSION}_windows_arm64_portable.zip" "${_PORTABLE_SHA256}")
    else()
        message(FATAL_ERROR "openidea: unsupported Windows architecture: ${VCPKG_TARGET_ARCHITECTURE}")
    endif()

    set(_extract_root "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-rel/portable-extract")
    file(REMOVE_RECURSE "${_extract_root}")
    file(MAKE_DIRECTORY "${_extract_root}")
    vcpkg_execute_in_download_mode(
        COMMAND "${CMAKE_COMMAND}" -E tar xf "${_PORTABLE}"
        WORKING_DIRECTORY "${_extract_root}"
    )
    file(INSTALL "${_extract_root}/" DESTINATION "${_OI_TOOLS}" USE_SOURCE_PERMISSIONS)

else()
    message(FATAL_ERROR "openidea: unsupported target platform: ${TARGET_TRIPLET}")
endif()

vcpkg_install_copyright(FILE_LIST "${OI_LICENSE}")
file(INSTALL
    "${CMAKE_CURRENT_LIST_DIR}/usage"
    DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}"
)
