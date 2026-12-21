# Rainmeter for macOS

Rainmeter requires a skin INI path at launch. With Xcode 16 or later, run these commands from the repository root to build and launch Rainmeter with a skin.

```sh
./Mac/Build.sh
BuildOut/Mac/Release/Rainmeter.app/Contents/MacOS/Rainmeter /path/to/skin.ini
```

To run from Xcode, open `Mac/Rainmeter.xcodeproj` and add the absolute path to the skin
under **Edit Scheme → Run → Arguments → Arguments Passed On Launch**.
