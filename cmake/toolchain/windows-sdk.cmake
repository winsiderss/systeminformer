#
# Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
#
# This file is part of System Informer.
#
# Builds against the Windows SDK NuGet packages pinned in packages.config when
# they have been restored to the packages directory, as Directory.Build.props
# does for MSBuild. Otherwise the SDK set up by vcvarsall is used, with a
# warning.
#
# vcvarsall still puts its SDK in INCLUDE and LIB. The compiler is given /X to
# ignore INCLUDE. The linker cannot ignore LIB, but /LIBPATH is searched first.
#
# Sets:
#   SI_WINDOWS_SDK_VERSION - SDK version of the packages, e.g. 10.0.28000.0.
#   SI_WINDOWS_SDK_BIN_DIR - Host architecture SDK tools directory.
#   SI_WINDOWS_SDK_INCLUDE_DIRS - SDK header directories.
#

get_filename_component(_si_root "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
file(STRINGS "${_si_root}/packages.config" _si_sdk_package
    REGEX "id=\"Microsoft\\.Windows\\.SDK\\.CPP\""
)
if(NOT _si_sdk_package MATCHES "version=\"(([0-9]+\\.[0-9]+\\.[0-9]+)\\.[0-9]+)\"")
    message(FATAL_ERROR "Microsoft.Windows.SDK.CPP not found in packages.config")
endif()
set(_si_package_version "${CMAKE_MATCH_1}")
set(_si_sdk_version "${CMAKE_MATCH_2}.0")

if(CMAKE_SYSTEM_PROCESSOR STREQUAL "ARM64")
    set(_si_sdk_arch "arm64")
elseif(CMAKE_SYSTEM_PROCESSOR STREQUAL "AMD64")
    set(_si_sdk_arch "x64")
elseif(CMAKE_SYSTEM_PROCESSOR STREQUAL "x86")
    set(_si_sdk_arch "x86")
else()
    message(FATAL_ERROR "Unknown system processor: ${CMAKE_SYSTEM_PROCESSOR}")
endif()

if(CMAKE_HOST_SYSTEM_PROCESSOR STREQUAL "ARM64")
    set(_si_sdk_host_arch "arm64")
elseif(CMAKE_HOST_SYSTEM_PROCESSOR STREQUAL "AMD64")
    set(_si_sdk_host_arch "x64")
else()
    set(_si_sdk_host_arch "x86")
endif()

set(_si_sdk_dir "${_si_root}/packages/Microsoft.Windows.SDK.CPP.${_si_package_version}/c")
set(_si_sdk_lib_dir "${_si_root}/packages/Microsoft.Windows.SDK.CPP.${_si_sdk_arch}.${_si_package_version}/c")
set(_si_sdk_include_dir "${_si_sdk_dir}/Include/${_si_sdk_version}")
set(_si_sdk_bin_dir "${_si_sdk_dir}/bin/${_si_sdk_version}/${_si_sdk_host_arch}")

if(EXISTS "${_si_sdk_include_dir}/um/windows.h" AND EXISTS "${_si_sdk_lib_dir}/um/${_si_sdk_arch}/kernel32.lib")
    set(SI_WINDOWS_SDK_VERSION "${_si_sdk_version}")
    set(SI_WINDOWS_SDK_BIN_DIR "${_si_sdk_bin_dir}")

    set(SI_WINDOWS_SDK_INCLUDE_DIRS
        "${_si_sdk_include_dir}/ucrt"
        "${_si_sdk_include_dir}/um"
        "${_si_sdk_include_dir}/shared"
        "${_si_sdk_include_dir}/winrt"
        "${_si_sdk_include_dir}/cppwinrt"
    )

    #
    # INCLUDE also holds the installed SDK, which would silently supply any
    # header the packages lack. /X drops INCLUDE, so add back the rest of it in
    # the same order: the VC headers, then the SDK, then the .NET Framework SDK
    # (metahost.h, corhdr.h), which the package props add for MSBuild as well.
    #
    cmake_path(SET _si_vctools_dir NORMALIZE "$ENV{VCToolsInstallDir}")
    if(NOT _si_vctools_dir)
        message(FATAL_ERROR "VCToolsInstallDir environment variable is not set")
    endif()
    set(_si_system_include_dirs "${_si_vctools_dir}include" ${SI_WINDOWS_SDK_INCLUDE_DIRS})
    cmake_path(SET _si_netfxsdk_dir NORMALIZE "$ENV{NETFXSDKDir}")
    if(_si_netfxsdk_dir)
        list(APPEND _si_system_include_dirs "${_si_netfxsdk_dir}include/um")
    endif()

    #
    # These must be searched the way INCLUDE is. They are system headers, or
    # clang-cl reports the case mismatches the SDK has. For clang-cl, /imsvc
    # also keeps them after clang's own headers; with /external:I the VC
    # intrinsic headers would replace clang's. For cl, /external:I keeps
    # /external:W3, where CMake's standard include directories add W0.
    #
    if(CMAKE_C_COMPILER STREQUAL "clang-cl")
        set(_si_system_include_flag "/imsvc")
    else()
        set(_si_system_include_flag "/external:I")
    endif()

    list(APPEND SI_COMPILE_FLAGS_INIT /X)
    foreach(_si_sdk_include ${_si_system_include_dirs})
        cmake_path(NATIVE_PATH _si_sdk_include NORMALIZE _si_sdk_include)
        list(APPEND SI_COMPILE_FLAGS_INIT "${_si_system_include_flag}\"${_si_sdk_include}\"")
    endforeach()

    set(CMAKE_RC_STANDARD_INCLUDE_DIRECTORIES ${SI_WINDOWS_SDK_INCLUDE_DIRS})

    foreach(_si_sdk_lib_path "ucrt/${_si_sdk_arch}" "um/${_si_sdk_arch}")
        cmake_path(SET _si_sdk_lib_native NORMALIZE "${_si_sdk_lib_dir}/${_si_sdk_lib_path}")
        cmake_path(NATIVE_PATH _si_sdk_lib_native _si_sdk_lib_native)
        list(APPEND SI_LINK_FLAGS_INIT "/LIBPATH:\"${_si_sdk_lib_native}\"")
    endforeach()

    set(CMAKE_RC_COMPILER "${_si_sdk_bin_dir}/rc.exe")
    set(CMAKE_MC_COMPILER "${_si_sdk_bin_dir}/mc.exe")

    message(STATUS "Windows SDK: ${_si_sdk_version} (packages)")
else()
    message(WARNING
        "Windows SDK packages not restored, using the installed SDK. Restore "
        "them with: nuget restore packages.config -PackagesDirectory packages"
    )
endif()

unset(_si_root)
unset(_si_sdk_package)
unset(_si_package_version)
unset(_si_sdk_version)
unset(_si_sdk_arch)
unset(_si_sdk_host_arch)
unset(_si_sdk_dir)
unset(_si_sdk_lib_dir)
unset(_si_sdk_include_dir)
unset(_si_sdk_bin_dir)
unset(_si_sdk_include)
unset(_si_sdk_lib_path)
unset(_si_sdk_lib_native)
unset(_si_vctools_dir)
unset(_si_system_include_flag)
unset(_si_system_include_dirs)
unset(_si_netfxsdk_dir)
