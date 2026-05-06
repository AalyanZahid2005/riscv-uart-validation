#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>
#include <errno.h>
#include <sys/select.h>

/**
 * Initializes and configures the UART port.
 * 
 * @param device_path Path to the serial device (e.g., /dev/ttyUSB0)
 * @return File descriptor on success, -1 on failure
 */
int init_uart(const char *device_path) {
    // Open the serial port
    // O_RDWR: Read/Write access
    // O_NOCTTY: Don't make this device the controlling terminal for the process
    // O_NDELAY/O_NONBLOCK: Open in non-blocking mode (we'll handle blocking via select)
    int fd = open(device_path, O_RDWR | O_NOCTTY | O_NONBLOCK);
    
    if (fd < 0) {
        fprintf(stderr, "[ERROR] Failed to open %s: %s (errno %d)\n", 
                device_path, strerror(errno), errno);
        return -1;
    }

    // Read in existing settings, and handle any error
    struct termios tty;
    if (tcgetattr(fd, &tty) != 0) {
        fprintf(stderr, "[ERROR] tcgetattr failed: %s (errno %d)\n", strerror(errno), errno);
        close(fd);
        return -1;
    }

    // Configure 8N1 (8 data bits, No parity, 1 Stop bit) - Industry Standard
    tty.c_cflag &= ~PARENB;        // Clear parity bit, disabling parity
    tty.c_cflag &= ~CSTOPB;        // Clear stop field, only one stop bit
    tty.c_cflag &= ~CSIZE;         // Clear all bits that set the data size
    tty.c_cflag |= CS8;            // 8 bits per byte
    
    // Disable hardware flow control
    tty.c_cflag &= ~CRTSCTS;       
    
    // Turn on READ & ignore ctrl lines (CLOCAL = 1)
    tty.c_cflag |= CREAD | CLOCAL; 

    // Local modes: Disable canonical mode, echo, and signals
    tty.c_lflag &= ~ICANON;
    tty.c_lflag &= ~ECHO;          // Disable echo
    tty.c_lflag &= ~ECHOE;         // Disable erasure
    tty.c_lflag &= ~ECHONL;        // Disable new-line echo
    tty.c_lflag &= ~ISIG;          // Disable interpretation of INTR, QUIT and SUSP

    // Input modes: Disable software flow control & special byte handling
    tty.c_iflag &= ~(IXON | IXOFF | IXANY); 
    tty.c_iflag &= ~(IGNBRK|BRKINT|PARMRK|ISTRIP|INLCR|IGNCR|ICRNL); 

    // Output modes: Prevent special interpretation of output bytes (raw output)
    tty.c_oflag &= ~OPOST;         
    tty.c_oflag &= ~ONLCR;         

    // Set baud rate to 115200
    cfsetispeed(&tty, B115200);
    cfsetospeed(&tty, B115200);

    // Save termios settings, checking for errors
    // TCSANOW applies the changes immediately
    if (tcsetattr(fd, TCSANOW, &tty) != 0) {
        fprintf(stderr, "[ERROR] tcsetattr failed: %s (errno %d)\n", strerror(errno), errno);
        close(fd);
        return -1;
    }

    return fd;
}

int main(int argc, char *argv[]) {
    // Default to /dev/ttyUSB0 if no argument is provided
    const char *device_path = (argc > 1) ? argv[1] : "/dev/ttyUSB0";
    
    printf("[INFO] Attempting to open UART device: %s\n", device_path);
    int fd = init_uart(device_path);
    if (fd < 0) {
        return EXIT_FAILURE; // init_uart already printed the specific error
    }
    printf("[INFO] Successfully configured %s at 115200 8N1.\n", device_path);

    // Transmit a test message
    const char *msg = "Hello RISC-V M-Mode Firmware!\r\n";
    ssize_t bytes_written = write(fd, msg, strlen(msg));
    
    if (bytes_written < 0) {
        fprintf(stderr, "[ERROR] Write failed: %s (errno %d)\n", strerror(errno), errno);
        close(fd);
        return EXIT_FAILURE;
    }
    printf("[INFO] Transmitted %zd bytes: %s", bytes_written, msg);

    // Receive incoming data using select() for timeout handling
    printf("[INFO] Waiting for a response (5-second timeout)...\n");
    
    fd_set read_fds;
    struct timeval timeout;
    char rx_buffer[256];
    
    // Clear the read set and add our file descriptor
    FD_ZERO(&read_fds);
    FD_SET(fd, &read_fds);

    // Set timeout to 5 seconds
    timeout.tv_sec = 5;
    timeout.tv_usec = 0;

    // Monitor the file descriptor
    int select_result = select(fd + 1, &read_fds, NULL, NULL, &timeout);

    if (select_result < 0) {
        fprintf(stderr, "[ERROR] select() failed: %s (errno %d)\n", strerror(errno), errno);
    } else if (select_result == 0) {
        printf("[WARN] Receive timed out. No data received from %s.\n", device_path);
    } else {
        // Data is available to read
        if (FD_ISSET(fd, &read_fds)) {
            memset(rx_buffer, 0, sizeof(rx_buffer)); // Clear buffer
            ssize_t bytes_read = read(fd, rx_buffer, sizeof(rx_buffer) - 1);
            
            if (bytes_read < 0) {
                fprintf(stderr, "[ERROR] Read failed: %s (errno %d)\n", strerror(errno), errno);
            } else if (bytes_read == 0) {
                printf("[INFO] Device disconnected or returned EOF.\n");
            } else {
                // Ensure null termination for safe printing
                rx_buffer[bytes_read] = '\0';
                printf("[INFO] Received %zd bytes: \n---\n%s\n---\n", bytes_read, rx_buffer);
            }
        }
    }

    // Graceful cleanup
    printf("[INFO] Closing serial port.\n");
    close(fd);
    
    return EXIT_SUCCESS;
}