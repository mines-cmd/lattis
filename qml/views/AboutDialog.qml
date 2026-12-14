pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

AppDialog {
    id: root

    signal updateRequested()

    carded: false
    size: "medium"
    // The wordmark under the ✕ already names the app.
    title: ""
    width: Math.min(Theme.about.width, parent.width - 2 * Theme.gameEditor.padding)
    leftPadding: Theme.about.sidePadding
    rightPadding: Theme.about.sidePadding
    bottomPadding: 0

    header: AppUpdate.hasUpdate ? updateNotice : null

    Component {
        id: updateNotice

        NoticeBar {
            implicitHeight: Theme.layout.toolbarHeight
            neutral: AppUpdate.skipped
            parts: [{ text: (AppUpdate.skipped ? qsTr("Update skipped") : qsTr("Update available")) + "  " },
                    { text: Qt.application.version + " → " + AppUpdate.latestVersion, chip: true }]

            SettingsButton {
                Layout.preferredHeight: Theme.notice.buttonHeight
                text: AppUpdate.skipped ? qsTr("Unskip")
                    : AppUpdate.canReplace ? qsTr("Update") : qsTr("Open release page")
                flat: true
                textColor: AppUpdate.skipped ? Theme.notice.neutralActionText : Theme.notice.actionText
                font.weight: Theme.font.emphasisWeight
                onClicked: {
                    if (AppUpdate.skipped) {
                        AppUpdate.unskip()
                    } else {
                        root.close()
                        root.updateRequested()
                    }
                }
            }
        }
    }

    AboutContent {
        Layout.fillWidth: true
        Layout.topMargin: AppUpdate.hasUpdate ? Theme.about.logoSpacing : 0
        backgroundColor: Theme.gameEditor.plainBackground
        labelColor: Theme.gameEditor.labelColor
        footerInset: root.leftPadding
    }
}
