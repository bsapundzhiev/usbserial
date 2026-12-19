/*  usbserial_linux.c - Arduino communications on a USB to serial converter.
 *
 *  Copyright (C) 2015  Borislav Sapundzhiev <bsapundjiev_AT_gmail.com>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>
 *
 */
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <termios.h>
#include <poll.h>
#include <errno.h>
#include <unistd.h>
#include <sys/ioctl.h>

#include "usbserial.h"

static void linux_serial_port_close(struct serial_opt *serial);
static int linux_serial_port_open(struct serial_opt *serial);
static int linux_serial_port_read(int fd, char *read_buffer, size_t max_chars_to_read);
static int linux_serial_port_write(int fd, const char *write_buffer);
static int linux_serial_port_bytes_available(struct serial_opt *serial);

usbserial_ops linux_opts = {

    .serial_port_close = linux_serial_port_close,
    .serial_port_open = linux_serial_port_open,
    .serial_port_read = linux_serial_port_read,
    .serial_port_write = linux_serial_port_write,
    .serial_port_bytes_available = linux_serial_port_bytes_available,
};

usbserial_ops * serial_initialize(struct serial_opt * options)
{
    return &linux_opts;
}


void linux_serial_port_close(struct serial_opt *serial)
{
    tcsetattr(serial->handler,TCSANOW,&(serial)->options);
        close(serial->handler);
}

int linux_serial_port_open(struct serial_opt *serial)
{
    struct termios options;

    serial->handler = open(serial->name,  O_RDWR | O_NOCTTY | O_NONBLOCK );

    if (serial->handler != -1) {
        fcntl(serial->handler, F_SETFL, FNDELAY);

        if (tcgetattr(serial->handler, &serial->options) < 0) {
            int saved = errno;
            close(serial->handler); serial->handler = -1; errno = saved;
            return -1;
        }
        options = serial->options;
        if (cfsetispeed(&options, serial->baud) < 0 ||
            cfsetospeed(&options, serial->baud) < 0) { goto fail; }
        //options.c_cflag |= (CLOCAL | CREAD);
        //options.c_lflag |= ICANON;
        //http://stackoverflow.com/questions/6947413/how-to-open-read-and-write-from-serial-port-in-c
        options.c_cflag |= (CLOCAL | CREAD);    /* ignore modem controls */
        options.c_cflag &= ~CSIZE;
        options.c_cflag |= CS8;         /* 8-bit characters */
        options.c_cflag &= ~PARENB;     /* no parity bit */
        options.c_cflag &= ~CSTOPB;     /* only need 1 stop bit */
        options.c_cflag &= ~CRTSCTS;    /* no hardware flowcontrol */

        /* setup for non-canonical mode */
        options.c_iflag &= ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
        options.c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
        options.c_oflag &= ~OPOST;

        /* fetch bytes as they become available */
        options.c_cc[VMIN] = 0;
        options.c_cc[VTIME] = 10;

        /* Explicit controls must not be changed by hangup-on-close. */
        if (serial->dtr != -1 || serial->rts != -1) { options.c_cflag &= ~HUPCL; }
        if (tcsetattr(serial->handler, TCSANOW, &options) < 0) { goto fail; }
        int clear = 0, set = 0;
        if (serial->dtr == 0) { clear |= TIOCM_DTR; }
        if (serial->dtr == 1) { set |= TIOCM_DTR; }
        if (serial->rts == 0) { clear |= TIOCM_RTS; }
        if (serial->rts == 1) { set |= TIOCM_RTS; }
        /* Apply paired low states together, avoiding a deliberate intermediate
         * DTR/RTS combination. Linux may still assert lines during open(). */
        if ((clear && ioctl(serial->handler, TIOCMBIC, &clear) < 0) ||
            (set && ioctl(serial->handler, TIOCMBIS, &set) < 0)) { goto fail; }
        if (serial->dtr != -1 || serial->rts != -1) { serial->options.c_cflag &= ~HUPCL; }
    }

    return (serial->handler);
fail:
    {
        int saved = errno;
        tcsetattr(serial->handler, TCSANOW, &serial->options);
        close(serial->handler); serial->handler = -1; errno = saved;
        return -1;
    }
}

int linux_serial_port_read(int fd, char *read_buffer, size_t max_chars_to_read)
{
    int chars_read = read(fd, read_buffer, max_chars_to_read);

    return chars_read;
}

int linux_serial_port_write(int fd, const char *write_buffer)
{
    size_t len = strlen(write_buffer);
    size_t bytes_written = write(fd, write_buffer, len);
    tcdrain(fd);
    return (bytes_written == len);
}

static int linux_serial_port_bytes_available(struct serial_opt *serial)
{
    int n = -1;
    if (ioctl(serial->handler, FIONREAD, &n) < 0) {
        perror("ioctl failed");
        return -1;
    }
    return n;
}

static volatile sig_atomic_t terminal_stop;

static void stop_terminal(int signal_number)
{
    (void)signal_number;
    terminal_stop = 1;
}

static int write_terminal_input(int fd, const unsigned char *buffer, size_t count)
{
    while (count && !terminal_stop) {
        ssize_t written = write(fd, buffer, count);
        if (written > 0) {
            buffer += written;
            count -= written;
        } else if (written < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            struct pollfd serial = {.fd = fd, .events = POLLOUT};
            if (poll(&serial, 1, -1) < 0 && errno != EINTR) { return -1; }
            if (serial.revents & (POLLERR | POLLHUP | POLLNVAL)) { errno = EIO; return -1; }
        } else if (written == 0 || errno != EINTR) {
            if (written == 0) { errno = EIO; }
            return -1;
        }
    }
    return 0;
}

static int forward_terminal(int fd)
{
    struct pollfd ports[] = {
        {.fd = STDIN_FILENO, .events = POLLIN},
        {.fd = fd, .events = POLLIN},
    };
    unsigned char buffer[256];

    while (!terminal_stop) {
        if (poll(ports, 2, -1) < 0) {
            if (errno == EINTR) { continue; }
            return -1;
        }
        for (size_t i = 0; i < 2; ++i) {
            if (ports[i].revents & (POLLERR | POLLNVAL)) { errno = EIO; return -1; }
            if (!(ports[i].revents & POLLIN)) {
                if (ports[i].revents & POLLHUP) { return 0; }
                continue;
            }

            ssize_t count = read(ports[i].fd, buffer, sizeof(buffer));
            if (count < 0 && (errno == EINTR || errno == EAGAIN)) { continue; }
            if (count <= 0) { return count; }
            if (i == 0) {
                unsigned char *escape = memchr(buffer, 0x1d, count);
                if (write_terminal_input(fd, buffer, escape ? escape - buffer : count) < 0) {
                    return -1;
                }
                if (escape) { return 0; }
            } else if (fwrite(buffer, 1, count, stdout) != (size_t)count || fflush(stdout) == EOF) {
                return -1;
            }
        }
    }
    return 0;
}

int linux_serial_terminal(int fd)
{
    struct termios saved, raw;
    if (tcgetattr(STDIN_FILENO, &saved) < 0) {
        perror("save terminal settings");
        return -1;
    }

    const int signals[] = {SIGINT, SIGTERM, SIGHUP, SIGPIPE};
    struct sigaction action = {.sa_handler = stop_terminal};
    struct sigaction previous[sizeof(signals) / sizeof(*signals)];
    sigemptyset(&action.sa_mask);
    terminal_stop = 0;
    size_t installed = 0;
    int result = -1;
    while (installed < sizeof(signals) / sizeof(*signals)) {
        if (sigaction(signals[installed], &action, &previous[installed]) < 0) {
            perror("set terminal signal handler");
            goto restore_handlers;
        }
        ++installed;
    }

    raw = saved;
    cfmakeraw(&raw);
    raw.c_oflag = saved.c_oflag;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) < 0) {
        perror("set terminal mode");
        goto restore_handlers;
    }

    fputs("Ctrl+] exits the serial terminal.\n", stderr);
    result = forward_terminal(fd);
    if (result < 0 && !terminal_stop) { perror("serial terminal"); }
    if (tcsetattr(STDIN_FILENO, TCSANOW, &saved) < 0) {
        perror("restore terminal settings");
        result = -1;
    }

restore_handlers:
    while (installed) {
        --installed;
        sigaction(signals[installed], &previous[installed], NULL);
    }
    return result;
}
