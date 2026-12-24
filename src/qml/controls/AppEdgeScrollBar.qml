import QtQuick

// Keep the thumb outside the clipped content margins.
AppScrollBar {
    required property Item view

    parent: view.parent
    anchors.top: view.top
    anchors.bottom: view.bottom
    anchors.right: parent.right
}
