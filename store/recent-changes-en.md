Version 1.2.2:
- Fixed the weekday abbreviation in the time texts (chart window span, min/max times) being off by one day (Monday showed as Sunday)

Version 1.2.1:
- Fixed the 1-hour chart view x-axis labels piling up at the right edge (issue #37): labels now follow their bars across the whole scrollable chart, the midnight label ("Su") and the next day's hours are readable

Version 1.2.0:
- Fixed the price chart bottom (x-axis hour labels) being cut off on Jolla Phone hardware (issue #31)
- Added a vertical line at each midnight boundary in the chart (issue #32)
- Removed the white "now" dot on the axis; the current bar is highlighted with a stronger border instead
- Settings -> About: prices include VAT (25.5 %) but not transfer fees or electricity tax
