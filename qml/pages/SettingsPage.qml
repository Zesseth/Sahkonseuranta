// SPDX-License-Identifier: AGPL-3.0-or-later
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: settingsPage

    function fmt(v) {
        return Math.round(v)
    }

    function applyCheap(text) {
        var v = parseFloat(String(text).replace(",", "."))
        if (!isNaN(v))
            appSettings.cheapThreshold = v
        cheapField.text = fmt(appSettings.cheapThreshold)
        expensiveField.text = fmt(appSettings.expensiveThreshold)
    }

    function applyExpensive(text) {
        var v = parseFloat(String(text).replace(",", "."))
        if (!isNaN(v))
            appSettings.expensiveThreshold = v
        expensiveField.text = fmt(appSettings.expensiveThreshold)
    }

    onStatusChanged: {
        if (status === PageStatus.Deactivating) {
            applyCheap(cheapField.text)
            applyExpensive(expensiveField.text)
        }
    }

    SilicaFlickable {
        id: flick
        anchors.fill: parent
        // Content always fills at least the viewport, so the footer can sit
        // on the bottom edge of the screen; when the settings above grow,
        // the page scrolls and the footer stays the last item at the bottom
        contentHeight: Math.max(flick.height,
                                column.height + footer.height + 2 * Theme.paddingLarge)

        VerticalScrollDecorator {}

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                title: qsTr("Asetukset")
            }

            SectionHeader {
                text: qsTr("Hintarajat")
            }

            TextField {
                id: cheapField
                width: parent.width
                label: qsTr("Vihreä, kun hinta on korkeintaan (snt/kWh)")
                placeholderText: "5"
                text: fmt(appSettings.cheapThreshold)
                inputMethodHints: Qt.ImhDigitsOnly
                EnterKey.iconSource: "image://theme/icon-m-enter-next"
                EnterKey.onClicked: expensiveField.focus = true
                onActiveFocusChanged: {
                    if (!activeFocus)
                        applyCheap(text)
                }
            }

            TextField {
                id: expensiveField
                width: parent.width
                label: qsTr("Punainen, kun hinta on vähintään (snt/kWh)")
                placeholderText: "10"
                text: fmt(appSettings.expensiveThreshold)
                inputMethodHints: Qt.ImhDigitsOnly
                EnterKey.iconSource: "image://theme/icon-m-enter-close"
                EnterKey.onClicked: focus = false
                onActiveFocusChanged: {
                    if (!activeFocus)
                        applyExpensive(text)
                }
            }

            SectionHeader {
                text: qsTr("Graafin tarkkuus")
            }

            ComboBox {
                id: resolutionCombo
                width: parent.width
                label: qsTr("Palkkien hinnoittelu")
                // Reactive: reflects external changes to the setting
                currentIndex: appSettings.resolution === 60 ? 1 : 0
                // Writes only after construction, so index changes
                // during page build do not trigger redundant writes
                property bool ready: false
                Component.onCompleted: ready = true
                menu: ContextMenu {
                    MenuItem { text: qsTr("15 min") }
                    MenuItem { text: qsTr("1 tunti") }
                }
                onCurrentIndexChanged: {
                    if (ready)
                        appSettings.resolution = currentIndex === 1 ? 60 : 15
                }
            }

            // Generic section for feature toggles; more settings can be
            // added here later
            SectionHeader {
                text: qsTr("Lisäasetukset")
            }

            TextSwitch {
                width: parent.width
                text: qsTr("Ilmoita notifikaatiolla")
                description: qsTr("Ilmoitus, kun hintataso vaihtuu")
                checked: appSettings.notificationsEnabled
                onClicked: appSettings.notificationsEnabled = checked
            }

            SectionHeader {
                text: qsTr("Taustapäivitys")
            }

            ComboBox {
                id: backgroundCombo
                width: parent.width
                label: qsTr("Päivitysväli")
                readonly property var intervals: [0, 15, 30, 60]
                Component.onCompleted: currentIndex = intervals.indexOf(appSettings.backgroundMinutes)
                // Silica tracks the selected item; persist only explicit
                // menu selections rather than index changes during setup.
                menu: ContextMenu {
                    MenuItem { text: qsTr("Pois käytöstä") }
                    MenuItem { text: qsTr("15 min") }
                    MenuItem { text: qsTr("30 min") }
                    MenuItem { text: qsTr("60 min") }
                    onActivated: appSettings.backgroundMinutes = backgroundCombo.intervals[index]
                }
            }

            SectionHeader {
                text: qsTr("Tietoja")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.WordWrap
                text: qsTr("Kaikki hinnat sisältävät arvonlisäveron (ALV 25,5 %). Hintoihin ei sisälly verkkoyhtiön siirtomaksuja eikä sähköveroa.")
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
            }

        }

        // Footer pinned to the bottom edge of the screen (design decision):
        // with short content it rests on the screen's bottom edge, with long
        // content the page scrolls and the footer stays the last item
        Column {
            id: footer
            width: flick.width
            spacing: Theme.paddingSmall
            y: flick.contentHeight - footer.height - Theme.paddingLarge

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("Versio %1").arg(appVersion)
                      + " - <a href=\"https://github.com/Zesseth/Sahkonseuranta\">GitHub</a>"
                color: Theme.highlightColor
                linkColor: Theme.primaryColor
                font.pixelSize: Theme.fontSizeMedium
                textFormat: Text.RichText
                // The link is hardcoded above; only open the exact
                // expected URL, nothing a modified rich text could inject
                onLinkActivated: {
                    if (link === "https://github.com/Zesseth/Sahkonseuranta")
                        Qt.openUrlExternally(link)
                }
            }
        }
    }
}
