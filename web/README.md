# Browser firmware installer

The web root is `docs/`. Serve over HTTPS or localhost. A desktop Chromium browser with Web Serial connects directly to the board. No device log or serial data is sent to a server. The selected board and revision must match a release in the manifest. The browser checks the downloaded image with SHA-256 and the written flash with the esptool-js MD5 check.

From this directory, use Node 24 and Python 3 to rebuild and check the installer.

~~~sh
npm ci
npx esbuild serial.js --bundle --minify --format=esm --outfile=../docs/serial.js
python3 manifest.py
node test.mjs
python3 -m http.server 8080 --directory ../docs
~~~

The test simulates serial writes, verifies all three files and checks corrupt data and unsupported revisions. It never writes to hardware. Publish the contents of `docs/` together to the root of the `gh-pages` branch. Recheck that the published images match the board checksums. Local font and dependency licenses are in [credits.txt](../docs/credits.txt).
