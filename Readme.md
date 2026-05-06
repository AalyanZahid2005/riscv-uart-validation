# RISC-V M-Mode Firmware UART Validation

Author: Aalyan Zahid

This repository contains a C-based Linux system utility for validating UART communication with a RISC-V hardware board running M-Mode firmware. It is designed to evaluate Linux system programming, POSIX hardware interfacing, and robust non-blocking I/O error handling.

## Architecture & Implementation Details
This utility interfaces with standard Linux TTY devices (e.g., `/dev/ttyUSB0`) using the POSIX `termios` API. 
**Raw Mode Configuration:** The terminal is strictly configured for 8N1 raw I/O (disabling `ICANON`, `ECHO`, and software flow control) to ensure uncorrupted binary data transmission to the firmware.
**Non-Blocking I/O:** The file descriptor is opened with `O_NONBLOCK`.
**Robust Timeout Handling:** Instead of relying on `VMIN`/`VTIME` blocking, the program utilizes the `select()` system call. 

This allows the program to wait for exactly 5 seconds for a firmware response before gracefully timing out, preventing infinite hangs if the board is unresponsive.

## Build Instructions
This project uses standard POSIX APIs and does not require any external dependencies.

1. Clone the repository:
   ```bash
   git clone <your-github-repo-link-here>
   cd <your-repo-folder>

Compile the code using the provided Makefile:
make

## Run Instructions
Note: Ensure your user is part of the dialout or uucp group to access physical serial devices.

Run the executable, optionally providing the path to your serial device (defaults to /dev/ttyUSB0):


# Run with the default target
./uart_test

# Run with a specific hardware target
./uart_test /dev/ttyACM0
Virtual Testing (No Hardware Required)

## You can validate this utility using socat to create a virtual serial loopback:

## In Terminal 1, create the virtual ports:
socat -d -d pty,raw,echo=0 pty,raw,echo=0

## In Terminal 2, run the compiled test against the first port:
./uart_test /dev/pts/1

## In Terminal 3, send a mock firmware response to the second port:
echo "Fake M-Mode ACK" > /dev/pts/2