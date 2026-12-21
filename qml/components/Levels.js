// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Shared price-level helpers: the level of a price for the given
// thresholds, and the color of each level. Used by MainPage,
// PriceGraph and PriceBall so thresholds and colors live in one place.
//
// Levels: 0 = cheap, 1 = middle, 2 = expensive

.pragma library

var greenColor = "#2ecc71"
var yellowColor = "#f1c40f"
var redColor = "#e74c3c"

function levelOf(price, cheap, expensive) {
    if (price <= cheap)
        return 0
    if (price >= expensive)
        return 2
    return 1
}

function levelColor(level) {
    if (level === 0)
        return greenColor
    if (level === 2)
        return redColor
    return yellowColor
}

function colorOf(price, cheap, expensive) {
    return levelColor(levelOf(price, cheap, expensive))
}

// Decide whether a level-change notification should fire (issue #51).
// lastNotified is the level of the previous observation, -1 when nothing
// has been observed yet: the first observation only establishes the
// baseline and never notifies. A real level change notifies only when
// the user has enabled notifications in Settings (default off).
function shouldNotify(level, lastNotified, enabled) {
    if (level === lastNotified)
        return false
    if (lastNotified === -1)
        return false
    return enabled
}

// Smallest "nice" step (1/2/5 x 10^n) that is >= baseStep and keeps
// range/step <= maxCount. Bounding the step keeps the number of grid
// ticks and grid lines bounded even for extreme configured thresholds
// (re-review fix: a 1,000,000 cent threshold used to create 100k label
// delegates and 200k canvas grid lines on the UI thread). Normal ranges
// keep their original steps (10 above zero, 5 below / for the grid).
function boundedStep(range, baseStep, maxCount) {
    if (!(range > 0))
        return baseStep
    var candidates = []
    for (var e = -2; e <= 8; ++e) {
        var mag = Math.pow(10, e)
        candidates.push(1 * mag, 2 * mag, 5 * mag)
    }
    candidates.sort(function(a, b) { return a - b })
    for (var i = 0; i < candidates.length; ++i) {
        var s = candidates[i]
        if (s >= baseStep && range / s <= maxCount)
            return s
    }
    return candidates[candidates.length - 1]
}

// Y axis tick values: negative side with negStep, zero, then positive
// side from posStep upwards. Steps come from boundedStep() so the tick
// count stays bounded for any range.
function buildYTicks(tickBottom, tickTop, negStep, posStep) {
    var t = []
    for (var v = tickBottom; v < 0; v += negStep)
        t.push(v)
    t.push(0)
    for (var v2 = posStep; v2 <= tickTop + 0.001; v2 += posStep)
        t.push(v2)
    return t
}
