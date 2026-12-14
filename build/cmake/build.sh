#!/bin/bash


# Build script for building application and all dependend libraries

# Command line options:
#   [reldeb|release|debug]		build type
#   [2 [1..n]]					cpu count
#   [verbose]					enable cmake to call verbose makefiles
#   [omp]						mark this as the OpenMP build (uses bb-omp-gcc as build dir)
#   []

# Qt installed via aqtinstall (see ~/install-qt-6.9.3.sh).
# Override AQT_QT_VERSION / AQT_QT_PREFIX in the environment to point at a different install.
AQT_QT_VERSION="${AQT_QT_VERSION:-6.9.3}"
if [[ "$(uname)" == "Darwin" ]]; then
	# aqt installs the macOS desktop kit (clang_64) into <version>/macos
	AQT_QT_PREFIX="${AQT_QT_PREFIX:-$HOME/Qt/${AQT_QT_VERSION}/macos}"
else
	AQT_QT_PREFIX="${AQT_QT_PREFIX:-$HOME/Qt/${AQT_QT_VERSION}/gcc_64}"
fi

if [ -d "$AQT_QT_PREFIX" ]; then
	echo "Using aqt Qt at $AQT_QT_PREFIX"
	export PATH="$AQT_QT_PREFIX/bin:$PATH"
	export CMAKE_PREFIX_PATH="$AQT_QT_PREFIX${CMAKE_PREFIX_PATH:+:$CMAKE_PREFIX_PATH}"
	if [[ "$(uname)" != "Darwin" ]]; then
		export LD_LIBRARY_PATH="$AQT_QT_PREFIX/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
	fi
	export QT_PLUGIN_PATH="$AQT_QT_PREFIX/plugins"
	export QML2_IMPORT_PATH="$AQT_QT_PREFIX/qml"
	# bake aqt-Qt into the binary's RPATH so it does not silently fall back to system Qt (Fedora ships 6.11)
	CMAKE_OPTIONS="$CMAKE_OPTIONS -DCMAKE_BUILD_RPATH=$AQT_QT_PREFIX/lib -DCMAKE_INSTALL_RPATH=$AQT_QT_PREFIX/lib -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON"
else
	echo "WARN: $AQT_QT_PREFIX not found, falling back to legacy/system Qt paths"
	# legacy fallback (mac brew + old aqt locations)
	export PATH=~/Qt/5.15.2/gcc_64/bin:~/Qt/5.15.2/clang_64/bin:~/Qt/5.11.3/gcc_64/bin:~/Qt/5.11.3/clang_64/bin:$PATH
fi

# macOS: AppleClang has no bundled OpenMP runtime, use Homebrew's libomp (brew install libomp).
# FindOpenMP does not detect it on its own, so pass flags and library explicitly. IBK & co. use
# omp pragmas and are compiled with the global OpenMP flags, hence libomp is added to all links.
if [[ "$(uname)" == "Darwin" ]]; then
	LIBOMP_PREFIX="${LIBOMP_PREFIX:-$(brew --prefix libomp 2>/dev/null)}"
	if [ -f "$LIBOMP_PREFIX/lib/libomp.dylib" ]; then
		echo "Using libomp at $LIBOMP_PREFIX"
		OMP_FLAGS="-Xclang -fopenmp -I$LIBOMP_PREFIX/include"
		OMP_LINK="-L$LIBOMP_PREFIX/lib -lomp -Wl,-rpath,$LIBOMP_PREFIX/lib"
		CMAKE_OPTIONS="$CMAKE_OPTIONS -DOpenMP_C_FLAGS=\"$OMP_FLAGS\" -DOpenMP_CXX_FLAGS=\"$OMP_FLAGS\""
		CMAKE_OPTIONS="$CMAKE_OPTIONS -DOpenMP_C_LIB_NAMES=omp -DOpenMP_CXX_LIB_NAMES=omp"
		CMAKE_OPTIONS="$CMAKE_OPTIONS -DOpenMP_omp_LIBRARY=$LIBOMP_PREFIX/lib/libomp.dylib"
		CMAKE_OPTIONS="$CMAKE_OPTIONS -DCMAKE_EXE_LINKER_FLAGS=\"$OMP_LINK\" -DCMAKE_SHARED_LINKER_FLAGS=\"$OMP_LINK\""
	else
		echo "WARN: libomp not found (brew install libomp), OpenMP detection will likely fail"
	fi
	# Qt 6.9 qyieldcpu.h calls __yield() without including <arm_acle.h>; AppleClang >= 17 (Xcode 26)
	# rejects this as implicit declaration. Force-include the header on Apple Silicon.
	if [[ "$(uname -m)" == "arm64" ]]; then
		CMAKE_OPTIONS="$CMAKE_OPTIONS -DCMAKE_CXX_FLAGS=\"-include arm_acle.h\""
	fi
fi

CMAKELISTSDIR=$(pwd)/../..
BUILDDIR="bb"

# set defaults
CMAKE_BUILD_TYPE=" -DCMAKE_BUILD_TYPE:STRING=RelWithDebInfo"
MAKE_CPUCOUNT="8"
BUILD_DIR_SUFFIX="gcc"
COMPILER=""
SKIP_TESTS="false"
DISABLE_GUI=0

# parse parameters, except gprof and threadchecker
for var in "$@"
do

    if [[ $var = *[[:digit:]]* ]];
    then
		MAKE_CPUCOUNT=$var
		echo "Using $MAKE_CPUCOUNT CPUs for compilation"
    fi

    if [[ $var = "debug"  ]];
    then
		CMAKE_BUILD_TYPE=" -DCMAKE_BUILD_TYPE:STRING=Debug"
		echo "Debug build..."
    fi

    if [[ $var = "release"  ]];
    then
		CMAKE_BUILD_TYPE=" -DCMAKE_BUILD_TYPE:STRING=Release"
		echo "Release build..."
    fi

    if [[ $var = "reldeb"  ]];
    then
		CMAKE_BUILD_TYPE=" -DCMAKE_BUILD_TYPE:STRING=RelWithDebInfo"
		echo "RelWithDebInfo build..."
    fi

    if [[ $var = "gcc"  && $COMPILER = "" ]];
    then
		COMPILER="gcc"
		BUILD_DIR_SUFFIX="gcc"
		echo "GCC compiler build..."
		CMAKE_COMPILER_OPTIONS=""
	  fi

    if [[ $var = "verbose"  ]];
  	then
		CMAKE_OPTIONS="$CMAKE_OPTIONS -DCMAKE_VERBOSE_MAKEFILE:BOOL=ON"
	  fi

    if [[ $var = "omp"  ]];
    then
		BUILD_DIR_SUFFIX="omp-$BUILD_DIR_SUFFIX"
		echo "OpenMP build (separate build dir: bb-$BUILD_DIR_SUFFIX)..."
	  fi

done

# create build dir if not exists
BUILDDIR=$BUILDDIR-$BUILD_DIR_SUFFIX
if [ ! -d $BUILDDIR ]; then
    mkdir -p $BUILDDIR
fi

cd $BUILDDIR && eval cmake $CMAKE_OPTIONS $CMAKE_BUILD_TYPE $CMAKE_COMPILER_OPTIONS \"$CMAKELISTSDIR\" && make -j$MAKE_CPUCOUNT &&
cd $CMAKELISTSDIR &&
mkdir -p bin/release &&
echo "*** Copying IFC2BESTest to bin/release ***" &&
if [ -d build/cmake/$BUILDDIR/IFC2BESTest/IFC2BESTest.app ]
then
	# MacOS
	rm -rf bin/release/IFC2BESTest.app
	cp -r build/cmake/$BUILDDIR/IFC2BESTest/IFC2BESTest.app bin/release/IFC2BESTest.app &&
	cp build/cmake/$BUILDDIR/ImportIFCPlugin/libImportIFCPlugin.dylib bin/release/libImportIFCPlugin.dylib &&
    echo "All files copied successfully."
else
	if [ -e build/cmake/$BUILDDIR/IFC2BESTest/IFC2BESTest ]
	then
		cp build/cmake/$BUILDDIR/IFC2BESTest/IFC2BESTest bin/release/IFC2BESTest
		cp build/cmake/$BUILDDIR/ImportIFCPlugin/libImportIFCPlugin.so bin/release/libImportIFCPlugin.so
	fi
fi

