Version 1.4.0:
- New optional background refresh: in Settings ("Taustapäivitys" → "Päivitysväli") you can choose a 15, 30 or 60 minute interval (off by default). While the app is minimized, the cover price updates at the selected interval, aligned to the quarter-hour price changes. Background refresh does not wake a suspended phone
- The cover now also shows when prices were last refreshed
- Price-level change notifications are now checked only while the app is active in the foreground — background refresh never sends notifications
- More reliable fetching: a stale request is replaced as soon as the app returns to the foreground, and refreshes are aligned to price change boundaries
