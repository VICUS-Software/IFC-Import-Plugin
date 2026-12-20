# CMakeLists.txt file for IFC2BESTest and dependent libraries

# Require a fairly recent cmake version
cmake_minimum_required( VERSION 3.16 )

# macOS: the deployment target must be set before project(); Qt 6.9 requires macOS 13 or newer
if (APPLE)
	set( CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum macOS version" )
endif (APPLE)

# The project name
project( IFC2BESTest )

# enable @rpath on MacOS
cmake_policy(SET CMP0042 NEW)

# use new OpenGL libs when having both new and legacy OpenGL libs on Linux
cmake_policy(SET CMP0072 NEW)

# -------------------------------------------------------------
# MACRO definitions
# -------------------------------------------------------------

# Macros to hide/show cached variables.
# These two macros can be used to "hide" or "show" in the
# list of cached variables various variables and/or options
# that depend on other options.
# Note that once a variable is modified, it will preserve its
# value (hidding it merely makes it internal)

MACRO(HIDE_VARIABLE var)
  IF(DEFINED ${var})
    SET(${var} "${${var}}" CACHE INTERNAL "")
  ENDIF(DEFINED ${var})
ENDMACRO(HIDE_VARIABLE)

MACRO(SHOW_VARIABLE var type doc default)
  IF(DEFINED ${var})
    SET(${var} "${${var}}" CACHE "${type}" "${doc}" FORCE)
  ELSE(DEFINED ${var})
    SET(${var} "${default}" CACHE "${type}" "${doc}")
  ENDIF(DEFINED ${var})
ENDMACRO(SHOW_VARIABLE)

# -------------------------------------------------------------
# Initial commands
# -------------------------------------------------------------

# Uncomment this to enable detailed make output
#set( CMAKE_VERBOSE_MAKEFILE ON )

# Hide some more cache variables to keep things tidy
MARK_AS_ADVANCED(CMAKE_BACKWARDS_COMPATIBILITY)
MARK_AS_ADVANCED(EXECUTABLE_OUTPUT_PATH LIBRARY_OUTPUT_PATH)

# Set default build type
if (NOT CMAKE_BUILD_TYPE)
	set( CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING
		"Choose the type of build, options are: None Debug Release RelWithDebInfo MinSizeRel." FORCE)
endif (NOT CMAKE_BUILD_TYPE)

# Qt6 requires C++17
set( CMAKE_CXX_STANDARD 17 )
set( CMAKE_CXX_STANDARD_REQUIRED ON )

if (MSVC)

	# add VC compiler-specific flags (NONMINMAX define and disable "unsafe" warnings)
	# /Zc:__cplusplus is required for Qt6 to detect C++17 correctly
	# /permissive- enforces strict standard conformance needed for Qt 6.9
	set( CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /D\"NOMINMAX\" /wd4996 /Zc:__cplusplus /permissive-" )

else (MSVC)

	# on Unix we want really detailed warnings
	ADD_DEFINITIONS( -Wall -fPIC)
	# when building with gcc/icc add compile flag
	if (APPLE)
		#message( STATUS "Mac compiler ID = ${CMAKE_C_COMPILER_ID}" )
		if ( NOT CMAKE_C_COMPILER_ID MATCHES "GNU")
			set( CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -stdlib=libc++" )
		endif ( NOT CMAKE_C_COMPILER_ID MATCHES "GNU")
		# Qt 6.9's qyieldcpu.h uses the ARM ACLE intrinsic __yield() without including <arm_acle.h>.
		# Force-include it on Apple Silicon so the intrinsic is declared (recent clang turns the
		# implicit declaration into a hard error).
		if ( CMAKE_SYSTEM_PROCESSOR MATCHES "arm64|aarch64" )
			set( CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -include arm_acle.h" )
		endif ()
	endif (APPLE)

endif (MSVC)


# -------------------------------------------------------------
# Support for build flags (OpenMP) and Qt6 macros
# -------------------------------------------------------------

# The IFC converter is parallelized (opening matching, updateSpaces) and calls omp_* functions
# directly, hence OpenMP is mandatory. CMakeLists.pri configures the compiler flags for all
# platforms (including libomp from Homebrew on macOS).
set( USE_OMP ON CACHE BOOL "Build with OpenMP (required by IFCConvert)" FORCE )

include( externals/IBK/CMakeLists.pri )

# -------------------------------------------------------------
# Packages
# -------------------------------------------------------------

# automatically add CMAKE_CURRENT_SOURCE_DIR and CMAKE_CURRENT_BINARY_DIR to the include directories in every processed CMakeLists.txt
set(CMAKE_INCLUDE_CURRENT_DIR ON)

# finds Qt6 and sets the Qt6<Component>_INCLUDE_DIRS variables used by the libraries
vicus_find_qt_packages(Widgets Xml Svg PrintSupport Network Concurrent)

# OpenMP::OpenMP_CXX target, used by IFCConvert (flags are already set by CMakeLists.pri)
find_package(OpenMP REQUIRED)

if( APPLE )
	find_library(IOKIT NAMES IOKit REQUIRED)
	find_library(COREFOUNDATION NAMES CoreFoundation REQUIRED)
	find_library(SECURITY_FRAMEWORK Security REQUIRED)
	find_library(SYSTEM_CONFIGURATION SystemConfiguration REQUIRED)

	set(APPLE_FRAMEWORKS
		${IOKIT}
		${SECURITY_FRAMEWORK}
		${COREFOUNDATION}
		${SYSTEM_CONFIGURATION}
	)
endif( APPLE )

# -------------------------------------------------------------
# HiGHS Linear Programming Solver (pre-built, required by Vicus)
# -------------------------------------------------------------
set(HIGHS_DIR "${CMAKE_SOURCE_DIR}/externals/HiGHS")

if (NOT EXISTS "${HIGHS_DIR}/src/Highs.h")
	message(FATAL_ERROR "HiGHS not found in externals/HiGHS/. Run the download/build script for your platform in externals/HiGHS/ first.")
endif()

set(HIGHS_INCLUDE_DIRS "${HIGHS_DIR}/src")

find_library(HIGHS_LIBRARY_RELEASE NAMES highs
	PATHS "${HIGHS_DIR}/lib_x64"
	NO_DEFAULT_PATH)

find_library(HIGHS_LIBRARY_DEBUG NAMES highsd highs
	PATHS "${HIGHS_DIR}/lib_x64"
	NO_DEFAULT_PATH)

if (NOT HIGHS_LIBRARY_RELEASE)
	message(FATAL_ERROR "HiGHS library not found in externals/HiGHS/lib_x64/. Run the download/build script for your platform in externals/HiGHS/ first.")
endif()

set(HIGHS_LIBRARIES
	$<$<CONFIG:Debug>:${HIGHS_LIBRARY_DEBUG}>
	$<$<NOT:$<CONFIG:Debug>>:${HIGHS_LIBRARY_RELEASE}>
)

# Bake the HiGHS search paths into the RPATH of all executables, otherwise a system-wide
# libhighs.so.1 of a different version shadows our own and the app dies with an undefined
# symbol. Mind: build.sh sets CMAKE_BUILD_WITH_INSTALL_RPATH=ON and both RPATH variables
# (for Qt), which overrides the paths CMake would otherwise derive from the link line -
# hence we append to both variables instead of setting a target property.
if (UNIX)

	if (APPLE)
		set(RPATH_ORIGIN "@loader_path")
	else()
		set(RPATH_ORIGIN "$ORIGIN")
	endif()

	# 1. next to the executable (deployed layout in bin/release)
	# 2. externals/HiGHS/lib_x64, relative to bin/release (repository layout)
	# 3. externals/HiGHS/lib_x64, absolute (executable started from its build directory)
	set(HIGHS_RPATHS
		"${RPATH_ORIGIN}"
		"${RPATH_ORIGIN}/../../externals/HiGHS/lib_x64"
		"${HIGHS_DIR}/lib_x64"
	)

	list(APPEND CMAKE_BUILD_RPATH ${HIGHS_RPATHS})
	list(APPEND CMAKE_INSTALL_RPATH ${HIGHS_RPATHS})

endif()

# -------------------------------------------------------------
# Tools of the build chain
# -------------------------------------------------------------

# NandradCodeGenerator
add_subdirectory( NandradCodeGenerator NandradCodeGenerator )

# add subdirectories for all builds
add_subdirectory( externals/IBK IBK )
add_subdirectory( externals/IBKMK IBKMK )
add_subdirectory( externals/ifcplusplus ifcplusplus )
add_subdirectory( externals/Nandrad Nandrad )
add_subdirectory( externals/PolySkel PolySkel )
add_subdirectory( externals/VicOSM VicOSM )
add_subdirectory( externals/VicIFC VicIFC )
add_subdirectory( externals/VicDaylight VicDaylight )
add_subdirectory( externals/Vicus Vicus )
add_subdirectory( externals/IFCConvert IFCConvert )
add_subdirectory( externals/ifcplusplus/src/IfcPlusPlus/src/external/Carve Carve )
add_subdirectory( externals/clipper Clipper )
add_subdirectory( externals/QtExt QtExt )
add_subdirectory( externals/CCM CCM )
add_subdirectory( externals/DataIO DataIO )
add_subdirectory( externals/TiCPP TiCPP )
add_subdirectory( externals/IFCImportPlugin ImportIFCPlugin )

# Create _static aliases for libraries that only create non-suffixed targets
# (ImportIFCPlugin links against _static variants)
if(NOT TARGET IBK_static)
	add_library(IBK_static ALIAS IBK)
endif()
if(NOT TARGET IBKMK_static)
	add_library(IBKMK_static ALIAS IBKMK)
endif()
if(NOT TARGET TiCPP_static)
	add_library(TiCPP_static ALIAS TiCPP)
endif()
if(NOT TARGET QtExt_static)
	add_library(QtExt_static ALIAS QtExt)
endif()
if(NOT TARGET clipper_static)
	add_library(clipper_static ALIAS clipper)
endif()
if(NOT TARGET Carve_static)
	add_library(Carve_static ALIAS Carve)
endif()
if(NOT TARGET ifcplusplus_static)
	add_library(ifcplusplus_static ALIAS ifcplusplus)
endif()
if(NOT TARGET Nandrad_static)
	add_library(Nandrad_static ALIAS Nandrad)
endif()
if(NOT TARGET Vicus_static)
	add_library(Vicus_static ALIAS Vicus)
endif()
if(NOT TARGET IFCConvert_static)
	add_library(IFCConvert_static ALIAS IFCConvert)
endif()
if(NOT TARGET VicOSM_static)
	add_library(VicOSM_static ALIAS VicOSM)
endif()
if(NOT TARGET VicIFC_static)
	add_library(VicIFC_static ALIAS VicIFC)
endif()

# -------------------------------------------------------------
# applications
# -------------------------------------------------------------

add_subdirectory( IFC2BESTest IFC2BESTest)
