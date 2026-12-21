// SPDX-License-Identifier: AGPL-3.0-or-later
import QtQuick 2.6
import QtTest 1.2
import "../../qml/components/Levels.js" as Levels

// Unit tests for the shared price-level helpers in qml/components/Levels.js.
// The level-change notification in MainPage.qml (vibe/level-notifications)
// decides purely on Levels.levelOf(), so these boundary tests cover the
// notification trigger logic as well.
TestCase {
    name: "LevelsTest"

    // cheap = 5, expensive = 10 (c/kWh), the app defaults
    function test_levelOf_boundaries() {
        compare(Levels.levelOf(4.99, 5, 10), 0, "below cheap")
        compare(Levels.levelOf(5.0, 5, 10), 0, "exactly cheap is still cheap (<=)")
        compare(Levels.levelOf(5.01, 5, 10), 1, "just above cheap")
        compare(Levels.levelOf(9.99, 5, 10), 1, "just below expensive")
        compare(Levels.levelOf(10.0, 5, 10), 2, "exactly expensive is expensive (>=)")
        compare(Levels.levelOf(10.01, 5, 10), 2, "above expensive")
        compare(Levels.levelOf(-1, 5, 10), 0, "negative price clamped to cheap")
    }

    function test_levelOf_equal_thresholds() {
        // Settings clamps expensive >= cheap; levelOf must not crash or
        // misbehave when both are equal
        compare(Levels.levelOf(5, 5, 5), 0)
        compare(Levels.levelOf(6, 5, 5), 2)
    }

    function test_levelColor() {
        compare(Levels.levelColor(0), "#2ecc71", "cheap = green")
        compare(Levels.levelColor(1), "#f1c40f", "middle = yellow")
        compare(Levels.levelColor(2), "#e74c3c", "expensive = red")
    }

    function test_colorOf() {
        compare(Levels.colorOf(5, 5, 10), "#2ecc71")
        compare(Levels.colorOf(7, 5, 10), "#f1c40f")
        compare(Levels.colorOf(10, 5, 10), "#e74c3c")
    }

    // The notification trigger fires only when the level actually changes;
    // simulate a price sequence crossing the thresholds
    function test_level_change_sequence() {
        var last = -1
        var notified = []
        var seq = [3.0, 3.5, 6.0, 6.5, 11.0, 11.5, 2.0]
        for (var i = 0; i < seq.length; ++i) {
            var level = Levels.levelOf(seq[i], 5, 10)
            if (level !== last) {
                if (last !== -1)
                    notified.push(level)
                last = level
            }
        }
        compare(notified, [1, 2, 0], "level changes detected: cheap -> middle -> expensive -> cheap")
    }

    // Issue #51: the level-change notification. The first observation only
    // establishes the baseline (never notifies); after that a real level
    // change notifies only when notifications are enabled in Settings.
    function test_shouldNotify_baseline() {
        compare(Levels.shouldNotify(0, -1, true), false, "first observation is baseline only, even when enabled")
        compare(Levels.shouldNotify(2, -1, true), false, "first observation expensive is still baseline only")
        compare(Levels.shouldNotify(1, -1, false), false, "first observation with notifications off")
    }

    function test_shouldNotify_same_level() {
        compare(Levels.shouldNotify(1, 1, true), false, "same level never notifies")
        compare(Levels.shouldNotify(0, 0, true), false)
        compare(Levels.shouldNotify(2, 2, false), false)
    }

    function test_shouldNotify_change() {
        compare(Levels.shouldNotify(1, 0, true), true, "change cheap -> middle notifies when enabled")
        compare(Levels.shouldNotify(2, 1, true), true, "change middle -> expensive notifies when enabled")
        compare(Levels.shouldNotify(0, 2, true), true, "change expensive -> cheap notifies when enabled")
        compare(Levels.shouldNotify(1, 0, false), false, "change does not notify when disabled")
        compare(Levels.shouldNotify(2, 0, false), false, "even a big jump stays silent when disabled")
    }

    // Full notification session: baseline, then level changes with the
    // setting toggled mid-way, mirroring MainPage.checkLevelChange()
    function test_shouldNotify_session() {
        var last = -1
        var enabled = true
        var notifications = 0
        var seq = [3.0, 3.2, 7.0, 7.1, 12.0, 1.0] // levels: 0,0,1,1,2,0
        for (var i = 0; i < seq.length; ++i) {
            var level = Levels.levelOf(seq[i], 5, 10)
            if (Levels.shouldNotify(level, last, enabled))
                notifications++
            last = level
        }
        compare(notifications, 3, "baseline silent, then 3 changes notify (0->1, 1->2, 2->0)")

        // same sequence with notifications disabled: baseline tracked, nothing fires
        last = -1
        enabled = false
        notifications = 0
        for (var j = 0; j < seq.length; ++j) {
            var lvl = Levels.levelOf(seq[j], 5, 10)
            if (Levels.shouldNotify(lvl, last, enabled))
                notifications++
            last = lvl
        }
        compare(notifications, 0, "disabled: zero notifications, but baseline still tracked")
        compare(last, 0, "last observed level still updated while disabled")
    }

    // Re-review fix: tick/grid density must stay bounded for extreme
    // configured thresholds (a 1,000,000 cent threshold used to create
    // 100k label delegates and 200k canvas grid lines)
    function test_boundedStep_normalRangesUnchanged() {
        compare(Levels.boundedStep(20, 10, 12), 10, "0-20 range keeps the 10 cent tick step")
        compare(Levels.boundedStep(5, 5, 6), 5, "small negative range keeps the 5 cent step")
        compare(Levels.boundedStep(20, 5, 40), 5, "0-20 grid keeps the 5 cent line step")
    }

    function test_boundedStep_extremeRangesBounded() {
        var s = Levels.boundedStep(1000000, 10, 12)
        verify(s >= 10, "step never below base")
        verify(1000000 / s <= 12, "positive tick count bounded: step " + s)
        compare(s, 100000, "1e6 range uses clean 100000 step")
        var g = Levels.boundedStep(1000000, 5, 40)
        verify(1000000 / g <= 40, "grid line count bounded: step " + g)
        compare(g, 50000, "1e6 grid uses clean 50000 step")
        var n = Levels.boundedStep(1000000, 5, 6)
        verify(1000000 / n <= 6, "negative tick count bounded: step " + n)
    }

    function test_buildYTicks() {
        compare(Levels.buildYTicks(0, 20, 5, 10), [0, 10, 20], "normal positive range")
        compare(Levels.buildYTicks(-5, 20, 5, 10), [-5, 0, 10, 20], "negative bottom included")
        var big = Levels.buildYTicks(0, 1000000, 5, 100000)
        verify(big.length <= 13, "extreme range tick count bounded: " + big.length)
        compare(big[0], 0, "zero always present")
        compare(big[big.length - 1], 1000000, "top tick reached")
        compare(Levels.buildYTicks(0, 0, 5, 10), [0], "empty range still has zero")
    }
}
