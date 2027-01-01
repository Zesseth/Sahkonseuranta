Version 1.4.0:
- The cover shows when prices were last refreshed. Optional inactive refresh (off by default) updates the cover while the app is still running.

Version 1.3.0:
- Added price-level change notifications: a system notification when the price level changes (cheap / medium / expensive). Off by default — enable it in Settings ("Ilmoita notifikaatiolla"). Notifications are checked only while the app is active
- Fixed settings not persisting across app restarts and phone reboots on device
- Chart: threshold lines are now solid colored lines with their values shown on the Y axis
- Chart: pressing a bar shows its day, time and price above the bar — also while scrolled
- Chart: the scroll position no longer snaps back to "now" on every refresh
- Chart: threshold lines update immediately when thresholds change in Settings; the page title is now just "Pörssisähkö"
- Removed the Events View widget: the Jolla Store cannot ship it (the Harbour validator rejects the lipstick registration path), so it could never work in a Store install
