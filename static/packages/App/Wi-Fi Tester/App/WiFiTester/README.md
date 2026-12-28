# Wi-Fi Tester

Shows how good the Wi-Fi connection of a Miyoo Mini Plus or Mini Flip is: signal, ping, nearby networks and download speed. By robcodedev and Amiga500.

It only reads: the connection and its settings stay as they are.

## Buttons

| Button | What it does |
|:--|:--|
| A | Starts the speed test, from any tab |
| B | Stops the test, goes back, or exits from Overview |
| X | Checks the connection again |
| Y | Saves a log |
| L / R | Changes tab |
| Up / Down | Speed test: the server. Nearby: scrolls |
| Left / Right | Speed test: the size of the download |
| MENU, or START + SELECT | Exits |

The connection is checked when the app opens. The speed test does not wait for it: checks that were still running start again after the test.

## Speed test

It downloads 2, 10, 25 or 50 MB from the server you choose and discards them. When it ends the graph stays on the screen until the next test, also after a look at another tab.

The result depends on the whole path: Wi-Fi, internet connection, server and the console itself. A test ends after 120 seconds at most.

The server's certificate is not checked, because the console's clock can be wrong. Nothing personal is sent.

## Servers

The list is in `servers.json`, up to 24. An address must start with `https://` and lead straight to a file of at least 50 MB, or contain `{bytes}` where the size goes.

## Log

Y writes `/mnt/SDCARD/.tmp_update/logs/wifi-test-<date>.log`. It contains the names and addresses of your network and of those nearby, never passwords. Look at it before sharing it.

## Good to know

- Signal: closer to 0 is better. -60 dBm or more is strong, below -72 weak.
- Some routers do not answer to ping: the loss shown is then not real.
- The security in Nearby is an estimate from what each network announces.
