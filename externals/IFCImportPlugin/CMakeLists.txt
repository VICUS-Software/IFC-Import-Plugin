cmake_minimum_required(VERSION 3.16)

project(ImportIFCPlugin)

# C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Automatisierung für Qt MOC, UIC, RCC
# set(CMAKE_AUTOMOC ON)
# set(CMAKE_AUTOUIC ON)
# set(CMAKE_AUTORCC ON)

# Plugin-spezifisches Makro
add_definitions(-DQT_PLUGIN)

# Plugin-Ausgabe-Verzeichnis (analog zu DESTDIR/DLLDESTDIR)
# set(PLUGIN_OUTPUT_DIR ${PROJECT_SOURCE_DIR}/../../../bin/release)
# set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${PLUGIN_OUTPUT_DIR})
# set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PLUGIN_OUTPUT_DIR})

# Include-Verzeichnisse
include_directories(
	${PROJECT_SOURCE_DIR}/src
	${PROJECT_SOURCE_DIR}/../IBK/src
	${PROJECT_SOURCE_DIR}/../IBKMK/src
	${PROJECT_SOURCE_DIR}/../TiCPP/src
	${PROJECT_SOURCE_DIR}/../QtExt/src
	${PROJECT_SOURCE_DIR}/../ifcplusplus/src/IfcPlusPlus/src/ifcpp/IFC4X3/include
	${PROJECT_SOURCE_DIR}/../ifcplusplus/src/IfcPlusPlus/src/ifcpp/reader
	${PROJECT_SOURCE_DIR}/../ifcplusplus/src/IfcPlusPlus/src
	${PROJECT_SOURCE_DIR}/../ifcplusplus/src/IfcPlusPlus/src/external/Carve/src/include
	${PROJECT_SOURCE_DIR}/../ifcplusplus/src/IfcPlusPlus/src/external
	${PROJECT_SOURCE_DIR}/../ifcplusplus/src/IfcPlusPlus/src/external/glm
	${PROJECT_SOURCE_DIR}/../ifcplusplus/src/IfcPlusPlus/src/external/manifold/src/utilities/include
	${PROJECT_SOURCE_DIR}/../ifcplusplus/src/IfcPlusPlus/src/external/Carve/src/common
	${PROJECT_SOURCE_DIR}/../IFCConvert/src
	${PROJECT_SOURCE_DIR}/../Vicus/src
	${PROJECT_SOURCE_DIR}/../Nandrad/src
	${PROJECT_SOURCE_DIR}/../CCM/src
	${PROJECT_SOURCE_DIR}/../DataIO/src
	${PROJECT_SOURCE_DIR}/../VicOSM/src
	${PROJECT_SOURCE_DIR}/../VicIFC/src
	${PROJECT_SOURCE_DIR}/../VicDaylight/src
	${PROJECT_SOURCE_DIR}/../ifcplusplus/src/IfcPlusPlus/src/external/glm/glm
	${PROJECT_SOURCE_DIR}/../clipper/src
)

# Qt Module
find_package(Qt6 REQUIRED COMPONENTS Core Widgets Gui)

# Quellen, Header, Forms
set(SRC_FILES
    ${PROJECT_SOURCE_DIR}/src/IFCImportPlugin.cpp
    ${PROJECT_SOURCE_DIR}/src/ImportIFCDialog.cpp
    ${PROJECT_SOURCE_DIR}/src/ImportIFCMessageHandler.cpp
)

set(LIB_HDRS
    ${PROJECT_SOURCE_DIR}/src/ImportIFCDialog.h
    ${PROJECT_SOURCE_DIR}/src/ImportIFCMessageHandler.h
#    ${PROJECT_SOURCE_DIR}/src/SVCommonPluginInterface.h
#    ${PROJECT_SOURCE_DIR}/src/SVImportPluginInterface.h
    ${PROJECT_SOURCE_DIR}/src/IFCImportPlugin.h
)

set(LIB_UIS
    ${PROJECT_SOURCE_DIR}/src/ImportIFCDialog.ui
)

set(METADATA_JSON_FILE ${PROJECT_SOURCE_DIR}/src/metadata.json)

# Resources: the compiled translations are embedded, so they are found wherever the host installs the plugin
set(LIB_QRCS ${PROJECT_SOURCE_DIR}/resources/ImportIFCPlugin.qrc)

qt6_add_resources( LIB_RC_SRCS ${LIB_QRCS} )
qt6_wrap_ui( LIB_UI_SRCS ${LIB_UIS} )
# moc embeds metadata.json (Q_PLUGIN_METADATA) - re-run moc when it changes, otherwise a changed
# plugin/vicus-version would not end up in the binary
qt6_wrap_cpp( LIB_MOC_SRCS ${LIB_HDRS} DEPENDS ${METADATA_JSON_FILE} )

# Vicus.lib references VICUS::KeywordListQt::Description() (e.g. from
# NetworkController::displayName()), but the KeywordListQt translation unit is
# compiled into the SIM-VICUS application target, not into Vicus.lib. A Windows
# DLL must resolve every symbol at link time (LNK2019/LNK1120), so the plugin has
# to compile this translation source itself. On Linux the .so tolerates the
# undefined symbol (resolved at load time by the host), which is why this only
# broke the Windows build. Compiling it into Vicus.lib is not an option — the app
# already links Vicus.lib and compiles KeywordListQt separately (would duplicate).
set(VICUS_KEYWORDLISTQT_SRC ${PROJECT_SOURCE_DIR}/../Vicus/srcTranslations/VICUS_KeywordListQt.cpp)

# Plugin-Bibliothek
add_library(ImportIFCPlugin SHARED
    ${SRC_FILES}
    ${LIB_MOC_SRCS}
    ${LIB_UI_SRCS}
    ${LIB_RC_SRCS}
	${METADATA_JSON_FILE}
	${VICUS_KEYWORDLISTQT_SRC}
)

# Weitere statische Bibliotheken (analog zu LIBS += ...)
target_link_libraries(ImportIFCPlugin PRIVATE
    IFCConvert_static
    Vicus
    VicOSM_static
    VicIFC_static
    VicDaylight
    Nandrad
    QtExt_static
    ifcplusplus_static
    clipper_static
    Carve_static
    TiCPP_static
    IBKMK_static
    IBK_static
    ${HIGHS_LIBRARIES}
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Xml
    Qt6::Svg
    Qt6::PrintSupport
)

# Optional: Windows-spezifische Libraries
if(WIN32)
    target_link_libraries(ImportIFCPlugin PRIVATE iphlpapi shell32)
endif()

if (APPLE)
	# The plugin is loaded by SIM-VICUS.app, whose bundled Qt frameworks and libhighs live in
	# Contents/Frameworks. Resolve @rpath/Qt*.framework and @rpath/libhighs.*.dylib there instead of
	# hard-coding the library locations of the build machine. The HiGHS paths (from the root
	# CMakeLists.txt) allow loading the plugin from the repository by IFC2BESTest.
	set_target_properties(ImportIFCPlugin PROPERTIES
		SUFFIX ".dylib"
		BUILD_WITH_INSTALL_RPATH ON
		INSTALL_RPATH "@executable_path/../Frameworks;@loader_path/../Frameworks;${HIGHS_RPATHS}"
	)
endif (APPLE)
