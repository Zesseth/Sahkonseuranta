# Sähkönseuranta

Finnish electricity spot prices at a glance — in Finnish.

Sähkönseuranta shows the current electricity spot price and the prices
ahead. The current price and its level are shown as a color-coded
ball: green = cheap, yellow = medium, red = expensive. A forecast
line tells when the level changes and to what price.

## Features

- Current spot price and level as a color ball (cheap / medium / expensive)
- Forecast: when the price level changes and at what price
- Scrollable price chart from "now" onwards, including tomorrow's
  prices; bars are colored by level and each midnight is marked with
  a vertical line in the chart
- Average, min and max price — and the time they occur
- Adjustable price thresholds (default 5 and 10 c/kWh) and resolution
  (15 min or 1 h) in Settings
- Cover page shows the current price without opening the app
- Automatic refresh when prices change; fetching pauses in the
  background
- Events View widget (Sailfish OS 5.x) via a separate companion
  package on OpenRepos/Chum

All prices include VAT (25.5 %) but not the grid company's transfer
fees or the electricity tax.

Prices come from the open porssisahko.net API. No account, no API
keys, no tracking (see PRIVACY.md). The UI is in Finnish.

License: AGPL-3.0-or-later. Source:
https://github.com/Zesseth/Sahkonseuranta
