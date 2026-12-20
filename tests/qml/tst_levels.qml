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
}
