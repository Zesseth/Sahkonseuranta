Version 1.3.0:
- Added price-level change notifications (issue #51): a system notification when the price level changes (cheap / medium / expensive). Off by default — enable it in Settings ("Ilmoita notifikaatiolla"). Notifications are checked while the app is open; Harbour apps cannot run in the background
- Fixed settings not persisting across app restarts and phone reboots on device (issue #47)
- Chart: threshold lines are now solid colored lines with their values shown on the Y axis (issue #52)
- Chart: pressing a bar shows its day, time and price above the bar — also while scrolled (issue #53)
- Chart: the scroll position no longer snaps back to "now" on every refresh (issue #54)
- Chart: threshold lines update immediately when thresholds change in Settings; the page title is now just "Pörssisähkö"
- Removed the Events View widget (issue #46): the Jolla Store cannot ship it (the Harbour validator rejects the lipstick registration path), so it could never work in a Store install
