### usbserial

Simple serial terminal emulator for linux and windows

DTR/RTS can be set explicitly on Linux and Windows:

```sh
./usbserial -d /dev/ttyACM0 -b 115200 -n -D 0 -R 0
```

`-D` selects DTR and `-R` selects RTS; each accepts only `0` or `1`. Omit an
option to retain the driver's default for that line. `-n` avoids extra CR/LF
because interactive stdin already supplies a newline. On Linux explicit
controls also disable HUPCL during use and close; other saved termios settings
are restored. A control-setting failure closes the port and reports an error.

Choose DTR and RTS levels for the connected device. Some drivers or hardware
may briefly assert these lines before usbserial can set them. Keep the port
free of other serial applications while using usbserial. On Linux, use a
`/dev/serial/by-id/` path if the device number changes between connections.

In line mode, `quit`, `bye`, or Ctrl+C close usbserial.

For a remote shell on Linux, use `-r` to send keystrokes as you type
and let the device control echo. Ctrl+C goes to the device. Ctrl+]
closes usbserial and restores the local terminal. Add `-p` to send Enter
once on connect to request a fresh prompt from an idle shell.

```sh
./usbserial -r -p -d /dev/ttyACM1 -b 115200
```

Run `make test` for Linux control-IO/error-path and CLI validation tests.
These mock control ioctls; they do not prove electrical open-time behavior.

