Version 1.3.0:
- Added price-level change notifications (issue #51): a system notification when the price level changes (cheap / medium / expensive). Off by default — enable it in Settings ("Ilmoita notifikaatiolla"). Notifications are checked while the app is open; Harbour apps cannot run in the background
- Fixed settings not persisting across app restarts and phone reboots on device (issue #47)
- Chart: threshold lines are now solid colored lines with their values shown on the Y axis (issue #52)
- Chart: pressing a bar shows its day, time and price above the bar — also while scrolled (issue #53)
- Chart: the scroll position no longer snaps back to "now" on every refresh (issue #54)
- Chart: threshold lines update immediately when thresholds change in Settings; the page title is now just "Pörssisähkö"
- Removed the Events View widget (issue #46): the Jolla Store cannot ship it (the Harbour validator rejects the lipstick registration path), so it could never work in a Store install

Version 1.2.2:
- Fixed the weekday abbreviation in the time texts (chart window span, min/max times) being off by one day (Monday showed as Sunday)

Version 1.2.1:
- Fixed the 1-hour chart view x-axis labels piling up at the right edge (issue #37): labels now follow their bars across the whole scrollable chart, the midnight label ("Su") and the next day's hours are readable

Version 1.2.0:
- Fixed the price chart bottom (x-axis hour labels) being cut off on Jolla Phone hardware (issue #31)
- Added a vertical line at each midnight boundary in the chart (issue #32)
- Removed the white "now" dot on the axis; the current bar is highlighted with a stronger border instead
- Settings -> About: prices include VAT (25.5 %) but not transfer fees or electricity tax
