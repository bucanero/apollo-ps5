# Building

Apollo PS5 uses the [LibreSCE SDK](https://github.com/LibreSCE/sdk) and its
[libraries](https://github.com/LibreSCE/packages-sdk). With Docker installed:

```sh
./build.sh
```

The package is `build/IV0000-APOL50004_00-APOLLO0000000PS5.pkg`. With the SDK
installed on the system, Docker isn't needed:

```sh
$LIBRE_SCE_SDK/bin/prospero-cmake -S . -B build
make -C build
```

## Status

This is a first boot test of the user interface. The app runs in its sandbox:

- settings and downloads are kept in `/download0/apollo/`
- saves can't be listed, mounted or changed yet
- account activation, `app.db` tools and the parental passcode are left out

## Logs

Apollo writes a log file from the first startup step, with the SDL and Mesa
messages too. The path is shown in a notification when the app starts. It's the
first of these folders that can be written:

1. `/data/apollo-ps5/`
2. `/mnt/usb0/apollo-ps5/` or `/mnt/usb1/apollo-ps5/`
3. `/download0/apollo/`, which is only mounted while the app is running: over FTP
   it's in `/mnt/sandbox/APOL50004_000/download0/apollo/`

`apollo.log` is the current run, and `apollo.old.log` the one before it. After a
crash, start the app once and read `apollo.old.log`.

Libraries are loaded before that: each has a `Module` line, in both logs. If one
is refused the app exits before it can write a log file, so look in the klog.
A notification shows its name, the error, and which of the `probe_*` test libraries
the PS5 accepted: they are listed in `tools/sign.py`.

It can be turned off in Settings > Enable Debug Log, but the startup is always
logged. The same Apollo lines go to the kernel log (klog), and start with
`[APOLLO]`.
