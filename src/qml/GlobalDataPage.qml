pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick

// Hosts the page that matches the kind of the selected global-data section.
// The loaded page is kept while switching between sections of the same kind.
Item {
    id: root
    property var section
    property var sessionSettings: App.runtimeSettings
    readonly property int kind: section ? section.kind : -1

    Component {
        id: nbtPage
        GlobalNbtPage {
            section: root.section
        }
    }

    Component {
        id: structurePage
        GlobalStructurePage {
            sessionSettings: root.sessionSettings
            section: root.section
        }
    }

    Loader {
        anchors.fill: parent
        sourceComponent: root.kind === GlobalDataSection.NbtKind ? nbtPage : root.kind
                                                                   === GlobalDataSection.StructureKind ? structurePage :
                                                                                                         null
    }
}
