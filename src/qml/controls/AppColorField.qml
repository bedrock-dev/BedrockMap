import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs

Row {
    id: root
    property string value
    signal edited(string color)

    width: Theme.ui(192)
    height: Theme.controlHeight
    spacing: Theme.gapSmall

    AppTextField {
        width: Math.max(0, root.width - pickerButton.width - root.spacing)
        height: root.height
        text: root.value
        placeholderText: qsTr("Color")
        onEditingFinished: root.edited(text)
    }

    AppIconButton {
        id: pickerButton
        anchors.verticalCenter: parent.verticalCenter
        buttonSize: Theme.iconButtonSmallSize
        iconName: "color_picker"
        label: qsTr("Choose color")
        onClicked: {
            colorDialog.selectedColor = root.value.length > 0 ? root.value : "#ffffff"
            colorDialog.open()
        }
    }

    ColorDialog {
        id: colorDialog
        title: qsTr("Choose color")
        options: ColorDialog.ShowAlphaChannel | ColorDialog.DontUseNativeDialog
        popupType: Popup.Item
        onAccepted: root.edited(selectedColor.toString())
    }
}
