#!/bin/bash


# Build script for building IFC2BESTest, the ImportIFCPlugin and all dependend libraries (Linux and macOS)

# Command line options:
#   [reldeb|release|debug]      build type (default: release)
#   [1..n]                      cpu count (defaults to number of available cores)
#   [gcc]                       compiler
#   [omp]                       accepted for compatibility - OpenMP is always enabled (required by IFCConvert)
#   [verbose]                   enable cmake to call verbose makefiles
#   [-DVAR=VALUE]               passed through to cmake
#
# Build directory (created next to this script, same scheme as SIM-VICUS):
#   bb-<gcc|clang>-<debug|reldeb|release>, e.g. bb-gcc-release
#
# macOS: OpenMP requires libomp ('brew install libomp'), see externals/IBK/CMakeLists.pri.

CMAKELISTSDIR=$(pwd)/../..
BUILDDIR=$(pwd)/"bb"

# detect platform
if [[ "$(uname)" == "Darwin" ]]; then
	IS_MAC=1
	PLUGIN_FILE="libImportIFCPlugin.dylib"
	BUILD_DIR_SUFFIX="clang"
	AQT_QT_KIT="macos"
	# Homebrew ships CMake 4.x, which rejects cmake_minimum_required() below 3.5 (ifcplusplus, Carve, ...)
	CMAKE_OPTIONS="$CMAKE_OPTIONS -DCMAKE_POLICY_VERSION_MINIMUM=3.5"
else
	IS_MAC=0
	PLUGIN_FILE="libImportIFCPlugin.so"
	BUILD_DIR_SUFFIX="gcc"
	AQT_QT_KIT="gcc_64"
fi

# set defaults
CMAKE_BUILD_TYPE=" -DCMAKE_BUILD_TYPE:STRING=Release"
BUILD_TYPE_SUFFIX="release"
MAKE_CPUCOUNT=$(nproc 2>/dev/null || sysctl -n hw.logicalcpu 2>/dev/null || echo 8)
COMPILER=""

# parse parameters
for var in "$@"
do

	# pass cmake cache definitions through, e.g. -DCMAKE_OSX_ARCHITECTURES=arm64
	if [[ $var = -D* ]];
	then
		CMAKE_OPTIONS="$CMAKE_OPTIONS $var"
		continue
	fi

	if [[ $var =~ ^[0-9]+$ ]];
	then
		MAKE_CPUCOUNT=$var
		echo "Using $MAKE_CPUCOUNT CPUs for compilation (user-specified)"
	fi

	if [[ $var = "debug"  ]];
	then
		CMAKE_BUILD_TYPE=" -DCMAKE_BUILD_TYPE:STRING=Debug"
		BUILD_TYPE_SUFFIX="debug"
		echo "Debug build..."
	fi

	if [[ $var = "release"  ]];
	then
		CMAKE_BUILD_TYPE=" -DCMAKE_BUILD_TYPE:STRING=Release"
		BUILD_TYPE_SUFFIX="release"
		echo "Release build..."
	fi

	if [[ $var = "reldeb"  ]];
	then
		CMAKE_BUILD_TYPE=" -DCMAKE_BUILD_TYPE:STRING=RelWithDebInfo"
		BUILD_TYPE_SUFFIX="reldeb"
		echo "RelWithDebInfo build..."
	fi

	if [[ $var = "gcc"  && $COMPILER = "" ]];
	then
		COMPILER="gcc"
		BUILD_DIR_SUFFIX="gcc"
		echo "GCC compiler build..."
		CMAKE_COMPILER_OPTIONS=""
	fi

	if [[ $var = "omp"  ]];
	then
		echo "OpenMP is always enabled (required by IFCConvert)"
	fi

	if [[ $var = "verbose"  ]];
	then
		CMAKE_OPTIONS="$CMAKE_OPTIONS -DCMAKE_VERBOSE_MAKEFILE:BOOL=ON"
	fi

done

# The plugin is loaded into the SIM-VICUS process, so it must be built against the very same Qt.
# SIM-VICUS uses the aqt install in ~/Qt/<version>/gcc_64 (macOS: ~/Qt/<version>/macos),
# see its build/cmake/install-qt-6.9.3.sh.
# Override AQT_QT_VERSION / AQT_QT_PREFIX in the environment to point at a different install.
AQT_QT_VERSION="${AQT_QT_VERSION:-6.9.3}"
AQT_QT_PREFIX="${AQT_QT_PREFIX:-$HOME/Qt/${AQT_QT_VERSION}/${AQT_QT_KIT}}"

if [ -d "$AQT_QT_PREFIX" ]; then
	echo "Using aqt Qt at $AQT_QT_PREFIX"
	export PATH="$AQT_QT_PREFIX/bin:$PATH"
	export CMAKE_PREFIX_PATH="$AQT_QT_PREFIX${CMAKE_PREFIX_PATH:+:$CMAKE_PREFIX_PATH}"
	export QT_PLUGIN_PATH="$AQT_QT_PREFIX/plugins"
	export QML2_IMPORT_PATH="$AQT_QT_PREFIX/qml"
	# bake aqt-Qt into the RPATH so the binaries do not silently fall back to system Qt (Fedora ships 6.11)
	export LD_LIBRARY_PATH="$AQT_QT_PREFIX/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
	CMAKE_OPTIONS="$CMAKE_OPTIONS -DCMAKE_BUILD_RPATH=$AQT_QT_PREFIX/lib -DCMAKE_INSTALL_RPATH=$AQT_QT_PREFIX/lib -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON"
	# macOS: the plugin resolves the Qt frameworks inside SIM-VICUS.app, see the APPLE block
	# in externals/IFCImportPlugin/CMakeLists.txt
else
	echo "WARN: $AQT_QT_PREFIX not found, falling back to system Qt6"
fi

# create build dir if not exists
BUILDDIR=$BUILDDIR-$BUILD_DIR_SUFFIX-$BUILD_TYPE_SUFFIX
if [ ! -d $BUILDDIR ]; then
	mkdir -p $BUILDDIR
fi

cd $BUILDDIR && cmake $CMAKE_OPTIONS $CMAKE_BUILD_TYPE $CMAKE_COMPILER_OPTIONS $CMAKELISTSDIR && make -j$MAKE_CPUCOUNT || exit 1

cd $CMAKELISTSDIR &&
mkdir -p bin/release &&
echo "*** Copying IFC2BESTest and $PLUGIN_FILE to bin/release ***" &&
if [ -d $BUILDDIR/IFC2BESTest/IFC2BESTest.app ]
then
	# MacOS
	rm -rf bin/release/IFC2BESTest.app
	cp -r $BUILDDIR/IFC2BESTest/IFC2BESTest.app bin/release/IFC2BESTest.app
else
	cp $BUILDDIR/IFC2BESTest/IFC2BESTest bin/release/IFC2BESTest
fi &&
if [ -e $BUILDDIR/ImportIFCPlugin/$PLUGIN_FILE ]
then
	rm -rf bin/release/$PLUGIN_FILE
	cp $BUILDDIR/ImportIFCPlugin/$PLUGIN_FILE bin/release/$PLUGIN_FILE &&
	echo "All files copied successfully."
else
	echo "ERROR: $BUILDDIR/ImportIFCPlugin/$PLUGIN_FILE not found" >&2
	exit 1
fi
