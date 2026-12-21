// SPDX-License-Identifier: AGPL-3.0-or-later
import QtQuick 2.6
import Sailfish.Silica 1.0
import "Levels.js" as Levels

// Scrollable bar chart starting at the current price period (history
// before "now" is dropped on every refresh). The current bar is
// highlighted, the configured thresholds are drawn as solid colored
// horizontal lines with their value labels, the x axis labels whole
// hours and the left y axis shows the value range in whole cents per
// kWh. Pressing a bar shows its price above the bar (issues #52/#53).
Item {
    id: graph

    property var bars: []
    property int nowIndex: -1
    property double cheapThreshold: 2.0
    property double expensiveThreshold: 10.0
    // Bar under the finger while pressed (-1 = not pressed), issue #53
    property int pressedIndex: -1

    // Bar width from the screen: aim for roughly 6.5 hours of quarter
    // bars or 14 hours of hourly bars visible at once, letting a
    // couple of bars run past the edge rather than squeezing tighter.
    readonly property double barWidth: {
        var barsPerScreen = appSettings.resolution === 60 ? 14 : 26
        return Math.max(plotAreaWidth / barsPerScreen, 2)
    }
    // Track the plot width explicitly to avoid binding loops with plotArea
    property double plotAreaWidth: 200
    onWidthChanged: plotAreaWidth = width - yAxisWidth
    // The initial scroll to "now" happens when bars arrive, which can
    // be before the final layout width is known; re-align once the
    // width settles so the view really starts at the current bar.
    onPlotAreaWidthChanged: {
        if (bars.length > 0 && nowIndex >= 0)
            scrollToNow()
    }
    readonly property int xAxisHeight: Theme.fontSizeTiny + 2 * Theme.paddingSmall
    readonly property int yAxisWidth: 2 * Theme.paddingSmall + Theme.fontSizeTiny * 1.6
    // Distance between two neighbouring hour labels: one bar at 60 min
    // resolution, four bars (one hour) at 15 min
    readonly property double hourLabelSpacing: barWidth * (appSettings.resolution === 60 ? 1 : 4)

    // Data-driven value range of the visible window (whole cents)
    readonly property double dataMax: {
        var m = 0.0
        for (var i = 0; i < bars.length; ++i)
            m = Math.max(m, bars[i].price)
        return m
    }
    readonly property double dataMin: {
        var m = 0.0
        for (var i = 0; i < bars.length; ++i)
            m = Math.min(m, bars[i].price)
        return m
    }
    // Nice-value scaling: top rounds up to the next whole ten
    // (a max of 28 -> 30, of 10.5 -> 20, of up to 10 -> 10); negative
    // prices extend the axis downward in steps of five cents. Zero is
    // always inside the range.
    readonly property double tickTop: dataMax <= 0.0 ? 0.0 : Math.ceil(dataMax / 10.0) * 10.0
    readonly property double tickBottom: dataMin >= 0.0 ? 0.0 : Math.floor(dataMin / 5.0) * 5.0
    readonly property double minV: tickBottom
    readonly property double maxV: Math.max(tickTop, tickBottom + 10.0)
    readonly property double pxPerUnit: plotArea.height / Math.max(maxV - minV, 0.001)
    readonly property double zeroFromBottom: (0.0 - minV) * pxPerUnit

    // Precomputed x axis ticks: every whole hour; the midnight tick
    // carries the weekday abbreviation of the new day
    readonly property var hourTicks: {
        var ticks = []
        for (var i = 0; i < bars.length; ++i) {
            var st = bars[i].start
            if (st.getMinutes() === 0)
                ticks.push({ i: i, hour: st.getHours(), day: st.getHours() === 0 ? weekdayAbbr(st) : "" })
        }
        return ticks
    }

    function weekdayAbbr(date) {
        return [qsTr("Su"), qsTr("Ma"), qsTr("Ti"), qsTr("Ke"), qsTr("To"), qsTr("Pe"), qsTr("La")][date.getDay()]
    }

    // Y axis ticks: every five cents below zero, every ten above
    readonly property var yTicks: {
        var t = []
        for (var v = tickBottom; v < 0; v += 5)
            t.push(v)
        t.push(0)
        for (var v2 = 10; v2 <= tickTop; v2 += 10)
            t.push(v2)
        return t
    }


    function yFromBottom(value) {
        return zeroFromBottom + value * pxPerUnit
    }

    function barColor(price) {
        return Levels.colorOf(price, cheapThreshold, expensiveThreshold)
    }

    function barX(index) {
        return index * barWidth
    }

    // "13,68" - same formatting as the main page
    function fmtPrice(v) {
        return v.toFixed(2).replace(".", ",")
    }

    function fmtThreshold(v) {
        return Math.round(v) + " snt"
    }

    // "Su 19:30" - weekday abbreviation + HH:mm
    function fmtDayTime(d) {
        function pad(n) { return n < 10 ? "0" + n : "" + n }
        return weekdayAbbr(d) + " " + pad(d.getHours()) + ":" + pad(d.getMinutes())
    }

    // Show the current bar as the first bar of the view so the user
    // scrolls forward from now. Accepts the index as an argument because
    // our own nowIndex binding may not have re-evaluated yet when the
    // caller's onBarsChanged fires.
    property int pendingNowIndex: -1
    // Auto-scroll to "now" only once (issue #54): later refreshes must not
    // yank the view back, so the user can browse the whole timeline
    property bool scrolledToNow: false
    function scrollToNow(idx) {
        if (scrolledToNow)
            return
        var target = (idx === undefined) ? nowIndex : idx
        if (target < 0 || bars.length === 0)
            return
        // Defer: at data-arrival time the layout bindings (bar width,
        // content width) may not have settled yet, which used to clamp
        // the view to the start of the data instead of "now".
        pendingNowIndex = target
        scrollTimer.restart()
    }

    Timer {
        id: scrollTimer
        interval: 50
        onTriggered: {
            if (graph.pendingNowIndex < 0 || graph.bars.length === 0)
                return
            var bw = graph.barWidth
            var x = graph.pendingNowIndex * bw
            var maxX = graph.bars.length * bw - scroll.width
            scroll.contentX = Math.max(0, Math.min(x, Math.max(0, maxX)))
            graph.scrolledToNow = true
        }
    }

    implicitHeight: Theme.itemSizeHuge
    clip: true

    // Y axis column on the left
    Item {
        id: yAxis
        anchors {
            top: parent.top
            left: parent.left
            bottom: axisRow.top
        }
        width: graph.yAxisWidth

        // The c/kWh unit lives in the chart caption; here only the values
        Repeater {
            model: graph.yTicks

            Label {
                anchors.right: parent.right
                anchors.rightMargin: Theme.paddingSmall
                // keep the number fully inside the axis column even at
                // the very top and bottom of the value range
                y: Math.min(Math.max(yAxis.height - graph.yFromBottom(modelData) - height / 2, 0),
                            yAxis.height - height)
                text: modelData
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeTiny
            }
        }
    }

    // Plot area: horizontally scrollable bars
    Item {
        id: plotArea
        anchors {
            top: parent.top
            left: parent.left
            leftMargin: graph.yAxisWidth
            right: parent.right
            bottom: parent.bottom
            bottomMargin: graph.xAxisHeight
        }
        clip: true

        Flickable {
            id: scroll
            anchors.fill: parent
            contentWidth: graph.bars.length * graph.barWidth
            contentHeight: height
            flickableDirection: Flickable.HorizontalFlick

            Row {
                id: barsRow
                spacing: 0
                y: 0
                height: scroll.height

                Repeater {
                    model: graph.bars

                    delegate: Item {
                        width: graph.barWidth
                        height: barsRow.height

                        Rectangle {
                            width: parent.width - 1
                            x: 0.5
                            y: model.modelData.price >= 0
                               ? parent.height - graph.yFromBottom(model.modelData.price)
                               : parent.height - graph.zeroFromBottom
                            height: Math.min(Math.abs(model.modelData.price) * graph.pxPerUnit, parent.height)
                            radius: Math.min(3, width / 2)
                            color: graph.barColor(model.modelData.price)
                            // "Now" highlight: a slightly emphasized border
                            // on the current bar (the axis no longer carries
                            // a separate marker dot on top of the hour label)
                            // "Now" bar and the bar under the finger share
                            // the same highlight (issue #53)
                            border.width: (index === graph.nowIndex || index === graph.pressedIndex) ? 3 : 0
                            border.color: Theme.primaryColor
                        }
                    }
                }
            }

            // Threshold dashes and the average line, scrolling with the bars
            Canvas {
                id: linesCanvas
                // Explicit geometry (no anchors.fill + width mix) so the
                // canvas unambiguously covers the whole scrollable content
                // and the lines scroll with the bars (issue #54)
                x: 0
                y: 0
                width: scroll.contentWidth
                height: scroll.height
                visible: graph.bars.length > 0

                onPaint: {
                    var ctx = getContext("2d")
                    ctx.clearRect(0, 0, width, height)
                    ctx.lineWidth = 1
                    // Qt 5.6 canvas has no setLineDash: draw the dashes by hand
                    function dashedH(color, value, dash, gap) {
                        if (value < graph.minV || value > graph.maxV)
                            return
                        var y = height - graph.yFromBottom(value)
                        ctx.strokeStyle = color
                        ctx.beginPath()
                        var x = 0
                        while (x < width) {
                            ctx.moveTo(x, y)
                            ctx.lineTo(Math.min(x + dash, width), y)
                            x += dash + gap
                        }
                        ctx.stroke()
                    }
                    function dashedV(color, x, dash, gap) {
                        ctx.strokeStyle = color
                        ctx.beginPath()
                        var y = 0
                        while (y < height) {
                            ctx.moveTo(x, y)
                            ctx.lineTo(x, Math.min(y + dash, height))
                            y += dash + gap
                        }
                        ctx.stroke()
                    }
                    // Gray grid: horizontal every five cents
                    var gridCol = Theme.rgba(Theme.secondaryColor, 0.35)
                    for (var v = graph.tickBottom; v <= graph.tickTop + 0.01; v += 5)
                        dashedH(gridCol, v, 3, 5)
                    // ...and vertical at every whole hour
                    for (var i = 0; i < graph.bars.length; ++i) {
                        if (graph.bars[i].start.getMinutes() === 0)
                            dashedV(gridCol, (i + 0.5) * graph.barWidth, 3, 5)
                    }
                    // Day change: a solid vertical line at the left edge
                    // of each new day's first bar (midnight), so the day
                    // boundary is visible in the plot, not only on the axis
                    ctx.lineWidth = 2
                    ctx.strokeStyle = Theme.primaryColor
                    for (var j = 0; j < graph.bars.length; ++j) {
                        var st = graph.bars[j].start
                        if (st.getHours() === 0 && st.getMinutes() === 0) {
                            var mx = j * graph.barWidth
                            ctx.beginPath()
                            ctx.moveTo(mx, 0)
                            ctx.lineTo(mx, height)
                            ctx.stroke()
                        }
                    }
                    // Threshold lines on top (issue #52), model A casing:
                    // a wider Theme.primaryColor underlay guarantees
                    // contrast against same-colored bars and any ambience
                    // (it flips light/dark automatically), while the level
                    // color line on top keeps the green/red meaning.
                    function solidH(color, value) {
                        if (value < graph.minV || value > graph.maxV)
                            return
                        var y = height - graph.yFromBottom(value)
                        ctx.strokeStyle = Qt.rgba(Theme.primaryColor.r,
                                                  Theme.primaryColor.g,
                                                  Theme.primaryColor.b, 0.6)
                        ctx.lineWidth = 4
                        ctx.beginPath()
                        ctx.moveTo(0, y)
                        ctx.lineTo(width, y)
                        ctx.stroke()
                        ctx.strokeStyle = color
                        ctx.lineWidth = 3
                        ctx.beginPath()
                        ctx.moveTo(0, y)
                        ctx.lineTo(width, y)
                        ctx.stroke()
                    }
                    solidH(graph.barColor(graph.cheapThreshold), graph.cheapThreshold)
                    solidH(graph.barColor(graph.expensiveThreshold), graph.expensiveThreshold)
                    ctx.lineWidth = 1

                    // Pressed bar (issue #53): dashed connector from the
                    // top label down to the top of the pressed bar. Theme
                    // color at 0.8 opacity stays readable on both light and
                    // dark ambiences (review fix; was hardcoded white).
                    if (graph.pressedIndex >= 0 && graph.pressedIndex < graph.bars.length) {
                        var bx = graph.barX(graph.pressedIndex) + graph.barWidth / 2
                        var bp = graph.bars[graph.pressedIndex].price
                        var barTop = height - graph.yFromBottom(Math.max(bp, 0))
                        var from = Theme.paddingSmall + pressedPriceLabel.height
                        if (barTop > from) {
                            ctx.strokeStyle = Qt.rgba(Theme.primaryColor.r,
                                                      Theme.primaryColor.g,
                                                      Theme.primaryColor.b, 0.8)
                            ctx.beginPath()
                            var yy = from
                            while (yy < barTop) {
                                ctx.moveTo(bx, yy)
                                ctx.lineTo(bx, Math.min(yy + 4, barTop))
                                yy += 8
                            }
                            ctx.stroke()
                        }
                    }
                }

                Connections {
                    target: graph
                    onBarsChanged: linesCanvas.requestPaint()
                    onPressedIndexChanged: linesCanvas.requestPaint()
                    // Thresholds changed in Settings: the lines are drawn
                    // imperatively, so repaint immediately (bar colors and
                    // value labels are bindings and update on their own)
                    onCheapThresholdChanged: linesCanvas.requestPaint()
                    onExpensiveThresholdChanged: linesCanvas.requestPaint()
                }
            }

            // Touch: press/hold a bar to show its price above it and
            // highlight the bar like the "now" bar (issue #53). The index
            // is computed in content coordinates so the label follows the
            // finger also while the chart scrolls.
            MouseArea {
                id: barTouch
                width: Math.max(scroll.contentWidth, scroll.width)
                height: scroll.height
                onPressed: updatePressed(mouse.x)
                onPositionChanged: if (pressed) updatePressed(mouse.x)
                onReleased: graph.pressedIndex = -1
                onCanceled: graph.pressedIndex = -1
                function updatePressed(mx) {
                    if (graph.bars.length === 0)
                        return
                    // mouse.x is already in content coordinates (the
                    // MouseArea is a child of the Flickable's contentItem),
                    // so do NOT add scroll.contentX here — that would
                    // double-count and point at a future bar (issue #53)
                    var i = Math.floor(mx / graph.barWidth)
                    graph.pressedIndex = Math.max(0, Math.min(i, graph.bars.length - 1))
                }
            }

            // Pressed bar readout: pinned to the top edge of the plot, two
            // lines (price, then day+time), connected to the bar with a
            // white dashed vertical line drawn in linesCanvas (#53)
            Label {
                id: pressedPriceLabel
                visible: graph.pressedIndex >= 0 && graph.pressedIndex < graph.bars.length
                width: Math.min(Math.max(graph.barWidth * 4, 90), Math.max(scroll.contentWidth, 1))
                x: Math.max(0, Math.min(graph.barX(graph.pressedIndex) + graph.barWidth / 2 - width / 2,
                                         Math.max(scroll.contentWidth - width, 0)))
                y: Theme.paddingSmall
                horizontalAlignment: Text.AlignHCenter
                text: visible
                      ? graph.fmtDayTime(graph.bars[graph.pressedIndex].start) + "\n"
                        + graph.fmtPrice(graph.bars[graph.pressedIndex].price) + " snt/kWh"
                      : ""
                color: Theme.primaryColor
                font.pixelSize: Theme.fontSizeSmall
                font.bold: true
            }

        }

        // Threshold value labels pinned to the right edge of the visible
        // plot (they don't scroll with the bars), issue #52. Legend
        // style, no background box (user UI feedback rejected the badge):
        // a small level-color square as the color key plus the value in
        // Theme.primaryColor, which is readable on any ambience.
        Item {
            anchors.right: parent.right
            anchors.rightMargin: Theme.paddingSmall
            width: cheapKey.width + Theme.paddingSmall / 2 + cheapLabel.width
            height: cheapLabel.height
            // label sits on top of the line. Collision handling: when the
            // two threshold lines are closer than one label height
            // (e.g. cheap/expensive 1 cent apart), the cheap label moves
            // below its own line so the two labels never overlap.
            y: {
                var lineY = parent.height - graph.yFromBottom(graph.cheapThreshold)
                var expLineY = parent.height - graph.yFromBottom(graph.expensiveThreshold)
                var expVisible = graph.bars.length > 0
                        && graph.expensiveThreshold >= graph.minV
                        && graph.expensiveThreshold <= graph.maxV
                var y = lineY - height - Theme.paddingSmall / 2
                if (expVisible && lineY - expLineY < height)
                    y = lineY + Theme.paddingSmall / 2
                return Math.min(Math.max(y, 0), parent.height - height)
            }
            visible: graph.bars.length > 0 && graph.cheapThreshold >= graph.minV
                     && graph.cheapThreshold <= graph.maxV
            Rectangle {
                id: cheapKey
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                width: 8
                height: 8
                radius: 2
                color: graph.barColor(graph.cheapThreshold)
                // same white/theme casing as the threshold lines, so the
                // color key stays visible even over same-colored bars
                border.width: 1.5
                border.color: Theme.secondaryColor
            }
            Label {
                id: cheapLabel
                anchors.left: cheapKey.right
                anchors.leftMargin: Theme.paddingSmall / 2
                anchors.verticalCenter: parent.verticalCenter
                text: graph.fmtThreshold(graph.cheapThreshold)
                color: Theme.secondaryColor
                // same tiny size as the grid/axis labels (user feedback)
                font.pixelSize: Theme.fontSizeTiny
                font.bold: true
            }
        }

        Item {
            anchors.right: parent.right
            anchors.rightMargin: Theme.paddingSmall
            width: expensiveKey.width + Theme.paddingSmall / 2 + expensiveLabel.width
            height: expensiveLabel.height
            // label sits on top of the line (bottom edge on the line)
            y: Math.min(Math.max(parent.height - graph.yFromBottom(graph.expensiveThreshold) - height - Theme.paddingSmall / 2, 0),
                        parent.height - height)
            visible: graph.bars.length > 0 && graph.expensiveThreshold >= graph.minV
                     && graph.expensiveThreshold <= graph.maxV
            Rectangle {
                id: expensiveKey
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                width: 8
                height: 8
                radius: 2
                color: graph.barColor(graph.expensiveThreshold)
                border.width: 1.5
                border.color: Theme.secondaryColor
            }
            Label {
                id: expensiveLabel
                anchors.left: expensiveKey.right
                anchors.leftMargin: Theme.paddingSmall / 2
                anchors.verticalCenter: parent.verticalCenter
                text: graph.fmtThreshold(graph.expensiveThreshold)
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeTiny
                font.bold: true
            }
        }
    }

    // X axis: hour labels positioned absolutely over their bars,
    // following the scroll position
    Item {
        id: axisRow
        anchors {
            left: plotArea.left
            right: plotArea.right
            bottom: parent.bottom
        }
        height: graph.xAxisHeight
        clip: true

        Item {
            x: -scroll.contentX
            width: Math.max(graph.bars.length * graph.barWidth, axisRow.width)
            height: parent.height

            Repeater {
                model: graph.hourTicks

                Label {
                    id: axisLabel
                    visible: modelData.i < graph.bars.length
                    // Center on the tick, but never let the label run past
                    // the content edges (e.g. midnight as the first/last
                    // bar). parent here is the inner content Item whose
                    // width is bars * barWidth — NOT the axisRow viewport,
                    // clamping against that would pile up every label
                    // beyond the visible area at one x position.
                    x: Math.max(0, Math.min(graph.barX(modelData.i) + graph.barWidth / 2 - width / 2,
                                             parent.width - width))
                    y: 0
                    readonly property string fullText: modelData.day !== ""
                          ? "00 " + modelData.day
                          : ("0" + modelData.hour).slice(-2)
                    // The midnight label carries the weekday ("00 Su"):
                    // drop the "00" if it would not fit between the
                    // neighbouring hour labels on a narrow screen
                    text: measurer.width <= graph.hourLabelSpacing - 2 ? fullText
                          : (modelData.day !== "" ? modelData.day : fullText)
                    color: Theme.secondaryColor
                    font.pixelSize: Theme.fontSizeTiny

                    Text {
                        id: measurer
                        visible: false
                        text: axisLabel.fullText
                        font.pixelSize: Theme.fontSizeTiny
                    }
                }
            }

        }
    }
}
