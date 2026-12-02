
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>

int main(void) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);

    if (sock == -1) {
        perror("socket");
        return 1;
    }

    struct sockaddr_in server = {0};
    server.sin_family = AF_INET;
    server.sin_port = htons(1337);
    inet_pton(AF_INET, "127.0.0.1", &server.sin_addr);

    if (connect(sock, (struct sockaddr *)&server, sizeof(server)) == -1) {
        perror("connect");
        close(sock);
        return 1;
    }

    // LIST request for "Vulcan"
    uint8_t request[] = {
        0x06,                   // Opcode
        0x00, 0x00, 0x00,       // Padding
        0x00, 0x00, 0x00, 0x00,// Session ID
        0x00, 0x06,             // Name length
        0x00, 0x00,             // Padding
        'V', 'u', 'l', 'c', 'a', 'n'
    };

    if (send(sock, request, sizeof(request), 0) != sizeof(request)) {
        perror("send");
        close(sock);
        return 1;
    }

    // Read response code
    uint8_t response_code;

    if (recv(sock, &response_code, 1, MSG_WAITALL) != 1) {
        printf("Failed to receive response.\n");
        close(sock);
        return 1;
    }

    printf("Response code: 0x%02X\n", response_code);

    if (response_code == 0x00) {
        // Read two-byte data length
        uint8_t length_bytes[2];

        if (recv(sock, length_bytes, 2, MSG_WAITALL) != 2) {
            printf("Failed to receive data length.\n");
            close(sock);
            return 1;
        }

        uint16_t data_length =
            ((uint16_t)length_bytes[0] << 8) | length_bytes[1];

        uint8_t data[65535];

        if (data_length > 0 &&
            recv(sock, data, data_length, MSG_WAITALL) != data_length) {
            printf("Failed to receive response data.\n");
            close(sock);
            return 1;
        }

        printf("Locations connected to Vulcan:\n");

        for (uint16_t i = 0; i < data_length;) {
            printf("- %s\n", (char *)&data[i]);
            i += (uint16_t)strlen((char *)&data[i]) + 1;
        }
    }

    close(sock);
    return 0;
}
