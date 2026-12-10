# arithmetic-kernel

A Linux character device that does signed 32-bit integer arithmetic
(`+ - * /`), a Python gateway server that exposes it to several clients over a
Unix domain socket, and a terminal client.

## Layout

| Path | Contents |
|---|---|
| `include/calc_ioctl.h` | Kernel/userspace interface: ioctl numbers, structs, operator codes |
| `kernel/` | The kernel module (`calc.ko`, creates `/dev/calc`) |
| `server/calc_server.py` | Python gateway server (also wraps the `/dev/calc` ioctls) |
| `client/calc_client.py` | Python terminal client |
## Building the kernel module

Requirements: a Linux machine, the headers for the
running kernel, GNU make and CMake 3.16 or newer.

```sh
sudo apt install build-essential cmake linux-headers-$(uname -r)

cmake -S . -B build
cmake --build build
```

The module is written to `build/kernel/kbuild/calc.ko`.

Load it, watch the kernel log, and unload it:

```sh
sudo insmod build/kernel/kbuild/calc.ko
ls -l /dev/calc
sudo dmesg -w            # in another terminal
sudo rmmod calc
```

Without CMake:

```sh
make -C /lib/modules/$(uname -r)/build M=$PWD/kernel modules
```

## Running

Python 3.10 or newer, standard library only. Each command below runs in its
own terminal:

```sh
sudo insmod build/kernel/kbuild/calc.ko
sudo dmesg -w                    # kernel log
python3 server/calc_server.py    # listens on /tmp/calc.sock
python3 client/calc_client.py    # start as many clients as you like
```

Stop the server with Ctrl-C, then unload the module with `sudo rmmod calc`.

## Protocol

Messages are ASCII lines ending in `\n`, sent over a Unix stream socket at
`/tmp/calc.sock`. Fields are separated by single spaces. A client leaves by
closing the socket.

| Direction | Message | Meaning |
|---|---|---|
| S → C | `OPS ADD:+ SUB:- MUL:* DIV:/` | Sent once when a client connects: the operations the kernel module supports |
| C → S | `CALC <OP> <a> <b>` | Compute `a OP b` |
| S → C | `ACK` | Request received and valid. A `RESULT` or `ERR` follows |
| S → C | `RESULT <n>` | The calculation succeeded |
| S → C | `ERR <message>` | Before `ACK`: the request was malformed. After `ACK`: the calculation failed (division by zero, overflow) |

Example session:

```
S: OPS ADD:+ SUB:- MUL:* DIV:/
C: CALC ADD 42 37
S: ACK
S: RESULT 79
C: CALC DIV 1 0
S: ACK
S: ERR division by zero
C: CALC POW 2 3
S: ERR invalid request
```
