/* Exercise the real Linux backend with mocked port/termios/ioctl calls. */
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>
#include <sys/ioctl.h>
static int closed, controlCalls, failControl, failGet, failSet;
static unsigned long requests[2];
static int masks[2];
static struct termios configured;
static int mockOpen(const char *name, int flags, ...) { (void)name; (void)flags; return 42; }
static int mockClose(int fd) { assert(fd == 42); closed++; return 0; }
static int mockFcntl(int fd, int command, ...) { assert(fd == 42 && command == F_SETFL); return 0; }
static int mockGet(int fd, struct termios *options) {
    assert(fd == 42);
    if (failGet) { errno = EIO; return -1; }
    memset(options, 0, sizeof(*options)); options->c_cflag = HUPCL | CRTSCTS;
    return 0;
}
static int mockSet(int fd, int action, const struct termios *options) {
    assert(fd == 42 && action == TCSANOW);
    configured = *options;
    if (failSet) { errno = EINVAL; return -1; }
    return 0;
}
static int mockIoctl(int fd, unsigned long request, ...) {
    assert(fd == 42 && controlCalls < 2);
    va_list args; va_start(args, request);
    requests[controlCalls] = request;
    masks[controlCalls++] = *va_arg(args, int *);
    va_end(args);
    if (failControl) { errno = ENOTTY; return -1; }
    return 0;
}
#define open mockOpen
#define close mockClose
#define fcntl mockFcntl
#define tcgetattr mockGet
#define tcsetattr mockSet
#define ioctl mockIoctl
#include "../usbserial_linux.c"
static struct serial_opt options(int dtr, int rts) {
    closed = controlCalls = failControl = failGet = failSet = 0;
    struct serial_opt serial = {.name = "mock", .handler = -1, .baud = B115200,
                                .dtr = dtr, .rts = rts};
    return serial;
}
int main(void) {
    struct serial_opt serial = options(-1, -1);
    assert(linux_serial_port_open(&serial) == 42 && !controlCalls);
    assert(configured.c_cflag & HUPCL);
    linux_serial_port_close(&serial); assert(closed == 1);
    serial = options(0, 0);
    assert(linux_serial_port_open(&serial) == 42 && controlCalls == 1);
    assert(requests[0] == TIOCMBIC && masks[0] == (TIOCM_DTR | TIOCM_RTS));
    assert(!(configured.c_cflag & (HUPCL | CRTSCTS)));
    linux_serial_port_close(&serial);
    assert(closed == 1 && !(configured.c_cflag & HUPCL));
    serial = options(1, 1);
    assert(linux_serial_port_open(&serial) == 42 && controlCalls == 1);
    assert(requests[0] == TIOCMBIS && masks[0] == (TIOCM_DTR | TIOCM_RTS));
    serial = options(0, 1);
    assert(linux_serial_port_open(&serial) == 42 && controlCalls == 2);
    assert(requests[0] == TIOCMBIC && masks[0] == TIOCM_DTR);
    assert(requests[1] == TIOCMBIS && masks[1] == TIOCM_RTS);
    serial = options(-1, 0);
    assert(linux_serial_port_open(&serial) == 42 && controlCalls == 1 && masks[0] == TIOCM_RTS);
    serial = options(1, -1);
    assert(linux_serial_port_open(&serial) == 42 && controlCalls == 1 && masks[0] == TIOCM_DTR);
    serial = options(0, 0); failControl = 1;
    assert(linux_serial_port_open(&serial) == -1 && serial.handler == -1 && closed == 1 && errno == ENOTTY);
    serial = options(0, 0); failGet = 1;
    assert(linux_serial_port_open(&serial) == -1 && serial.handler == -1 && closed == 1 && !controlCalls && errno == EIO);
    serial = options(0, 0); failSet = 1;
    assert(linux_serial_port_open(&serial) == -1 && serial.handler == -1 && closed == 1 && !controlCalls && errno == EINVAL);
    puts("Linux controls PASS: defaults, paired/mixed/individual states, HUPCL, fail-closed");
    return 0;
}
