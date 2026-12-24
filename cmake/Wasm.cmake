# The browser entry page is maintained in web/, rather than Qt's default shell.
set_target_properties(BedrockMap PROPERTIES NO_WASM_DEFAULT_FILES TRUE)
configure_file(web/index.html "${CMAKE_CURRENT_BINARY_DIR}/index.html" COPYONLY)
configure_file(web/coi-serviceworker.js "${CMAKE_CURRENT_BINARY_DIR}/coi-serviceworker.js" COPYONLY)
configure_file("${Qt6_DIR}/../../../plugins/platforms/qtloader.js"
    "${CMAKE_CURRENT_BINARY_DIR}/qtloader.js" COPYONLY)
# Qt's native browser file engine suspends while awaiting File System Access.
target_link_options(BedrockMap PRIVATE "$<$<CONFIG:Release>:-Os>" -sASYNCIFY=1 -sASYNCIFY_STACK_SIZE=1048576)

# The import scanner follows every optional QtQuick.Controls style. Static
# wasm links only the Basic style and the modules reachable from the QML tree.
set_target_properties(BedrockMap PROPERTIES QT_QML_MODULE_NO_IMPORT_SCAN TRUE)
target_link_libraries(BedrockMap PRIVATE
    Qt6::qmlplugin
    Qt6::modelsplugin
    Qt6::workerscriptplugin
    Qt6::qtqmlcoreplugin
    Qt6::qtquick2plugin
    Qt6::quickwindow
    Qt6::qquicklayoutsplugin
    Qt6::effectsplugin
    Qt6::qmlshapesplugin
    Qt6::qmlfolderlistmodelplugin
    Qt6::qtquicktemplates2plugin
    Qt6::qtquickcontrols2plugin
    Qt6::qtquickcontrols2implplugin
    Qt6::qtquickcontrols2basicstyleplugin
    Qt6::qtquickcontrols2basicstyleimplplugin
    Qt6::qtquickdialogsplugin
    Qt6::qtquickdialogs2quickimplplugin
)
qt_import_plugins(BedrockMap EXCLUDE_BY_TYPE qmltooling)
