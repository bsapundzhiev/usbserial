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

Use both lines low for the ESP32-S3 native USB console. Some drivers/hardware
may still assert lines briefly during open, before the application can set
them: these options cannot guarantee a glitch-free open. Do not run another
serial monitor or flasher on the same port. Prefer `/dev/serial/by-id/...` when
tty numbering changes. Press Enter for a fresh prompt if needed.

`quit`, `bye` or Ctrl-C exit this host application. Sending `exit` to Tabos
ends its linked console session; reset the board to start another session.

For a remote shell on Linux, use `-r` to send keystrokes as you type
and let the device control echo. Ctrl+C goes to the device. Ctrl+]
closes usbserial and restores the local terminal. Use the UART bridge
for Tabos images that put dash on UART0. Add `-p` to send Enter once
on connect so an already running shell prints a fresh prompt.

```sh
./usbserial -r -p -d /dev/ttyACM1 -b 115200 -D 0 -R 0
```

Run `make test` for Linux control-IO/error-path and CLI validation tests.
These mock control ioctls; they do not prove electrical open-time behavior.

