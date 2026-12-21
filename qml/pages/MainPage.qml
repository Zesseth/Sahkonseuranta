// SPDX-License-Identifier: AGPL-3.0-or-later
import QtQuick 2.6
import Sailfish.Silica 1.0
import Nemo.Notifications 1.0
import "../components"
import "../components/Levels.js" as Levels

Page {
    id: page

    Component.onCompleted: priceFetcher.refresh()

    // Developer/testing aid (issue #31): simulate a device whose visible
    // area is smaller than page.height - on the Jolla Phone (2026) the
    // bottom gesture/corner area eats into the page. The emulator cannot
    // reproduce that, so run the app there with e.g.
    //   SAHKONSEURANTA_TEST_BOTTOM_INSET=96 sailfish-qml harbour-sahkonseuranta
    // to verify the chart safe-area fix against phone-like conditions.
    // 0 (unset) in normal use, so this never affects real devices.
    readonly property int testBottomInset: {
        var v = parseInt(Qt.getenv("SAHKONSEURANTA_TEST_BOTTOM_INSET"))
        return isNaN(v) || v < 0 ? 0 : v
    }

    // Last price level a notification was published for; -1 = none yet.
    // The first fetch only establishes the baseline, later level changes
    // publish a system notification (a Harbour-allowed API).
    property int lastNotifiedLevel: -1
    // Snapshot of the resolution the level baseline was taken at; -1 =
    // no valid baseline yet. Deliberately NOT a binding to
    // appSettings.resolution: a live binding would update before
    // checkLevelChange() runs and defeat the resolution-switch guard
    // (re-review fix).
    property int levelBaselineResolution: -1

    function checkLevelChange() {
        if (!priceFetcher.hasData)
            return
        // Notify only when the ongoing interval is actually present in the
        // data — a gap must not publish based on a stale price (review
        // fix). Negative prices are valid and simply fall into the cheap
        // level, so they are not filtered here.
        if (priceFetcher.nowIndex < 0)
            return
        page.maybePublishTestNotification()
        var level = levelOf(priceFetcher.displayPrice)
        // The first valid observation only sets the baseline silently
        if (levelBaselineResolution === -1) {
            levelBaselineResolution = appSettings.resolution
            lastNotifiedLevel = level
            return
        }
        // A resolution switch changes displayPrice by design (quarter price
        // vs hour average): re-baseline silently instead of publishing a
        // spurious "level changed" notification (review fix)
        if (appSettings.resolution !== levelBaselineResolution) {
            levelBaselineResolution = appSettings.resolution
            lastNotifiedLevel = level
            return
        }
        // Baseline is always tracked; the notification itself only fires
        // on a real level change when enabled in Settings (default off)
        var notify = Levels.shouldNotify(level, lastNotifiedLevel,
                                         appSettings.notificationsEnabled)
        lastNotifiedLevel = level
        if (!notify)
            return
        levelNotification.summary = qsTr("Hinnan taso vaihtui: %1").arg(page.levelName(level))
        levelNotification.body = qsTr("Nykyinen hinta %1 snt/kWh on nyt %2 (kynnysarvot %3 / %4 snt/kWh).")
            .arg(page.fmtPrice(priceFetcher.displayPrice))
            .arg(page.levelName(level).toLowerCase())
            .arg(page.fmtPrice(appSettings.cheapThreshold))
            .arg(page.fmtPrice(appSettings.expensiveThreshold))
        levelNotification.publish()
    }

    // Threshold edits are configuration changes, not market events:
    // update the level baseline silently instead of publishing a
    // notification (user feedback — a settings change must not notify).
    function rebaselineLevel() {
        // A threshold edit during a data gap must INVALIDATE the old
        // baseline (re-review fix): otherwise the next valid observation
        // could report a "market change" that is really just the new
        // thresholds. -1 makes the next valid observation a silent
        // baseline again.
        if (!priceFetcher.hasData || priceFetcher.nowIndex < 0) {
            lastNotifiedLevel = -1
            levelBaselineResolution = -1
            return
        }
        lastNotifiedLevel = levelOf(priceFetcher.displayPrice)
        levelBaselineResolution = appSettings.resolution
    }

    // Dev-only hook (launch with SAHKONSEURANTA_TEST_NOTIFY=1 in the
    // environment, see TESTING.md): publish ONE clearly marked test
    // notification after the first valid data so the notification pipeline
    // can be tested without waiting for a real level change. testNotifyHook
    // is read in C++ (qgetenv) and is only true when the variable was
    // explicitly set in the launch environment — a normal launch from the
    // app grid or a Store install never has it set, so this path cannot
    // activate in production use. Independent of the notificationsEnabled
    // setting on purpose: the hook exists to test the notification channel
    // itself.
    property bool testNotificationDone: false
    function maybePublishTestNotification() {
        if (testNotificationDone || !testNotifyHook)
            return
        testNotificationDone = true
        levelNotification.summary = qsTr("TEST: ilmoituskanava toimii")
        levelNotification.body = qsTr("Tämä on kehitystestin ilmoitus (SAHKONSEURANTA_TEST_NOTIFY=1). Normaalikäytössä tätä ei näy.")
        levelNotification.publish()
    }

    function fmtPrice(v) {
        return v.toFixed(2).replace(".", ",")
    }

    // Price levels follow the thresholds configured in Settings
    function levelOf(price) {
        return Levels.levelOf(price, appSettings.cheapThreshold, appSettings.expensiveThreshold)
    }

    function levelName(level) {
        if (level === 0)
            return qsTr("Halpa")
        if (level === 2)
            return qsTr("Kallis")
        return qsTr("Keskitaso")
    }

    function levelNameIllative(level) {
        if (level === 0)
            return qsTr("halpaan tasoon")
        if (level === 2)
            return qsTr("kalliiseen tasoon")
        return qsTr("keskitasoon")
    }

    function levelColor(level) {
        return Levels.levelColor(level)
    }

    // Next bar whose level differs from the current one - the price may
    // change several times inside the same level before it actually
    // switches. null when the level holds to the end of the data.
    function nextLevelBar() {
        var bars = priceFetcher.allBars
        var now = priceFetcher.allNowIndex
        if (now < 0 || now >= bars.length)
            return null
        var curLevel = levelOf(priceFetcher.displayPrice)
        for (var i = now + 1; i < bars.length; ++i) {
            if (levelOf(bars[i].price) !== curLevel)
                return bars[i]
        }
        return null
    }

    // Cached per binding refresh so the labels can null-check safely
    readonly property var nextLevel: nextLevelBar()

    // Start time of the ongoing price period: the quarter start at
    // 15 min resolution, the hour start at 60 min
    function currentPeriodStart() {
        var i = priceFetcher.nowIndex
        if (i < 0 || i >= priceFetcher.bars.length)
            return ""
        return Qt.formatDateTime(priceFetcher.bars[i].start, "HH:mm")
    }

    SilicaFlickable {
        id: flick
        anchors {
            fill: parent
            // Keep the viewport clear of the screen's bottom edge
            // (gesture area / rounded corners): on Jolla Phone hardware
            // the visible area can be smaller than page.height, so the
            // chart must never be sized against the full page height.
            // testBottomInset additionally simulates that invisible
            // strip in the emulator (see the comment above).
            bottomMargin: Theme.paddingLarge + page.testBottomInset
        }
        contentHeight: column.height + Theme.paddingLarge

        Connections {
            target: priceFetcher
            onBarsChanged: page.checkLevelChange()
        }
        Connections {
            target: appSettings
            onCheapThresholdChanged: page.rebaselineLevel()
            onExpensiveThresholdChanged: page.rebaselineLevel()
        }

        Notification {
            id: levelNotification
            category: "x-nemo.transfer"
            appName: "Sähkönseuranta"
            appIcon: "image://theme/icon-m-notifications"
            previewSummary: summary
            previewBody: body
        }

        PullDownMenu {
            MenuItem {
                text: qsTr("Päivitä")
                onClicked: priceFetcher.refresh()
            }
            MenuItem {
                text: qsTr("Asetukset")
                onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml"))
            }
        }

        Column {
            id: column
            width: page.width
            spacing: Theme.paddingMedium

            PageHeader {
                id: header
                title: qsTr("Pörssisähkö")
            }

            // No data or loading placeholder
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                visible: !priceFetcher.hasData
                text: priceFetcher.loading ? qsTr("Ladataan...") : qsTr("Ei tietoja")
                color: priceFetcher.loading ? Theme.highlightColor : Theme.secondaryColor
                font.pixelSize: Theme.fontSizeLarge
                wrapMode: Text.WordWrap
                height: visible ? implicitHeight : 0
            }

            // Fetch error text. Also shown on top of stale data after a
            // failed refresh: without it an airplane-mode "Päivitä" would
            // silently leave the old prices looking current.
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                visible: !priceFetcher.loading && priceFetcher.errorString !== ""
                text: priceFetcher.errorString
                color: Theme.errorColor
                wrapMode: Text.WordWrap
                height: visible ? implicitHeight : 0
            }

            // Section 1: price level now + forecast of how long it holds
            Column {
                id: levelSection
                width: parent.width
                spacing: Theme.paddingMedium
                visible: priceFetcher.hasData
                // Positioners keep space for invisible items: collapse
                // so the no-data page is not followed by empty scroll
                height: visible ? implicitHeight : 0

                SectionHeader {
                    text: qsTr("Hinta on nyt klo %1").arg(page.currentPeriodStart())
                }

                Row {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * Theme.horizontalPageMargin
                    spacing: Theme.paddingLarge

                    PriceBall {
                        id: ball
                        price: priceFetcher.displayPrice
                        cheapThreshold: appSettings.cheapThreshold
                        expensiveThreshold: appSettings.expensiveThreshold
                        hasData: priceFetcher.hasData
                        anchors.verticalCenter: parent.verticalCenter
                    }

                    Column {
                        width: parent.width - ball.width - parent.spacing
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Theme.paddingSmall

                        Label {
                            text: qsTr("Taso nyt: %1")
                                  .arg(page.levelName(page.levelOf(priceFetcher.displayPrice)))
                            color: page.levelColor(page.levelOf(priceFetcher.displayPrice))
                            font.pixelSize: Theme.fontSizeLarge
                            font.bold: true
                        }

                        Label {
                            id: levelChangeLabel
                            width: parent.width
                            wrapMode: Text.WordWrap
                            text: page.nextLevel !== null
                                  ? qsTr("Vaihtuu %1")
                                        .arg(page.levelNameIllative(page.levelOf(page.nextLevel.price)))
                                  : qsTr("Hinta pysyy tällä tasolla koko näytettävän ajan")
                            color: page.nextLevel !== null
                                   ? page.levelColor(page.levelOf(page.nextLevel.price))
                                   : Theme.secondaryHighlightColor
                            font.pixelSize: Theme.fontSizeSmall
                        }

                        Label {
                            visible: page.nextLevel !== null
                            text: page.nextLevel !== null
                                  ? qsTr("klo %1 · %2 snt/kWh")
                                        .arg(Qt.formatDateTime(page.nextLevel.start, "HH:mm"))
                                        .arg(page.fmtPrice(page.nextLevel.price))
                                  : ""
                            color: Theme.secondaryHighlightColor
                            font.pixelSize: Theme.fontSizeSmall
                        }
                    }
                }
            }

            // Section 2: min / average / max over the chart window
            Column {
                id: statsSection
                width: parent.width
                spacing: Theme.paddingMedium
                visible: priceFetcher.hasData
                height: visible ? implicitHeight : 0

                Row {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * Theme.horizontalPageMargin
                    spacing: Theme.paddingLarge

                    Column {
                        width: (parent.width - 2 * parent.spacing) / 3
                        spacing: Theme.paddingSmall

                        Label {
                            text: qsTr("Alin")
                            color: Theme.secondaryColor
                            font.pixelSize: Theme.fontSizeSmall
                        }
                        Row {
                            spacing: Theme.paddingSmall

                            Label {
                                id: minValue
                                text: page.fmtPrice(priceFetcher.minPrice)
                                color: Theme.highlightColor
                                font.pixelSize: Theme.fontSizeLarge
                                font.bold: true
                            }
                            Label {
                                anchors.baseline: minValue.baseline
                                text: qsTr("snt/kWh")
                                color: Theme.secondaryColor
                                font.pixelSize: Theme.fontSizeExtraSmall
                            }
                        }
                        Label {
                            text: priceFetcher.minTimeText
                            color: Theme.secondaryColor
                            font.pixelSize: Theme.fontSizeTiny
                            visible: priceFetcher.minTimeText !== ""
                            height: visible ? implicitHeight : 0
                        }
                    }

                    Column {
                        width: (parent.width - 2 * parent.spacing) / 3
                        spacing: Theme.paddingSmall

                        Label {
                            text: qsTr("Keskiarvo")
                            color: Theme.secondaryColor
                            font.pixelSize: Theme.fontSizeSmall
                        }
                        Row {
                            spacing: Theme.paddingSmall

                            Label {
                                id: avgValue
                                text: page.fmtPrice(priceFetcher.avgPrice)
                                color: Theme.highlightColor
                                font.pixelSize: Theme.fontSizeLarge
                                font.bold: true
                            }
                            Label {
                                anchors.baseline: avgValue.baseline
                                text: qsTr("snt/kWh")
                                color: Theme.secondaryColor
                                font.pixelSize: Theme.fontSizeExtraSmall
                            }
                        }
                        Label {
                            text: priceFetcher.windowSpanText
                            color: Theme.secondaryColor
                            font.pixelSize: Theme.fontSizeTiny
                            visible: priceFetcher.windowSpanText !== ""
                            height: visible ? implicitHeight : 0
                        }
                    }

                    Column {
                        width: (parent.width - 2 * parent.spacing) / 3
                        spacing: Theme.paddingSmall

                        Label {
                            text: qsTr("Ylin")
                            color: Theme.secondaryColor
                            font.pixelSize: Theme.fontSizeSmall
                        }
                        Row {
                            spacing: Theme.paddingSmall

                            Label {
                                id: maxValue
                                text: page.fmtPrice(priceFetcher.maxPrice)
                                color: Theme.highlightColor
                                font.pixelSize: Theme.fontSizeLarge
                                font.bold: true
                            }
                            Label {
                                anchors.baseline: maxValue.baseline
                                text: qsTr("snt/kWh")
                                color: Theme.secondaryColor
                                font.pixelSize: Theme.fontSizeExtraSmall
                            }
                        }
                        Label {
                            text: priceFetcher.maxTimeText
                            color: Theme.secondaryColor
                            font.pixelSize: Theme.fontSizeTiny
                            visible: priceFetcher.maxTimeText !== ""
                            height: visible ? implicitHeight : 0
                        }
                    }
                }
            }

            // Section 3: the chart fills the rest of the screen
            Column {
                id: chartColumn
                width: parent.width
                spacing: Theme.paddingSmall
                visible: priceFetcher.hasData
                height: visible ? implicitHeight : 0

                SectionHeader {
                    id: chartCaption
                    text: appSettings.resolution === 60
                        ? qsTr("Tunnin keskiarvot c/kWh")
                        : qsTr("Vartin hinnat c/kWh")
                }

                PriceGraph {
                    id: graph
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * Theme.horizontalPageMargin
                    // Fill the rest of the flickable's visible viewport.
                    // chartColumn.y already accounts for the header, the
                    // placeholder/error labels, the level and stats
                    // sections and every spacing above, so no hand-tuned
                    // constants are needed; the flickable's bottomMargin
                    // keeps the axis labels above the screen's bottom edge.
                    height: flick.height
                           - Theme.paddingLarge
                           - chartColumn.y
                           - chartCaption.height
                           - chartColumn.spacing
                    bars: priceFetcher.allBars
                    nowIndex: priceFetcher.allNowIndex
                    cheapThreshold: appSettings.cheapThreshold
                    expensiveThreshold: appSettings.expensiveThreshold
                    // Pass the index directly: graph.nowIndex may
                    // not have re-evaluated yet when this fires
                    onBarsChanged: scrollToNow(priceFetcher.allNowIndex)
                }
            }
        }
    }
}
