
#include "protocol.h"
#include "server.h"

#include <sys/types.h>
#include <stdint.h>
#include <stdlib.h> // malloc() and free()

static uint16_t decode_u16_be(const uint8_t *bytes) {
    return ((uint16_t)bytes[0] << 8) | bytes[1];
}

static uint32_t decode_u32_be(const uint8_t *bytes) {
    return ((uint32_t)bytes[0] << 24) |
           ((uint32_t)bytes[1] << 16) |
           ((uint32_t)bytes[2] << 8)  |
           ((uint32_t)bytes[3]);
}

int read_u16(int client_fd, uint16_t *value) {
    uint8_t bytes[2];

    if (recv_all(client_fd, bytes, sizeof(bytes)) != sizeof(bytes)) {
        return -1;
    }

    *value = decode_u16_be(bytes);
    return 0;
}

int read_u32(int client_fd, uint32_t *value) {
    uint8_t bytes[4];

    if (recv_all(client_fd, bytes, sizeof(bytes)) != sizeof(bytes)) {
        return -1;
    }

    *value = decode_u32_be(bytes);
    return 0;
}

int read_login_header(int client_fd, LoginRequest *request) {
    // 11 byte buffer from specification. 
    //we have 3 bytes for padding, 4 bytes for session/padding, 2 bytes for username length, and 2 bytes for password length
    uint8_t fields[11];
    // here we receive the bytes. use our recv_all() function. 
    ssize_t received = recv_all(client_fd, fields, sizeof(fields));
    // 
    if (received != (ssize_t)sizeof(fields)) {
        return -1;
    }
    // now we can extract the lengths of username and password
    request->username_length = decode_u16_be(&fields[7]);
    request->password_length = decode_u16_be(&fields[9]);

    return 0;
}
// 
int read_login_credentials(int client_fd, LoginRequest *request) {

    // reject unreasonable lengths
    if (request->username_length == 0 ||
        request->username_length > 255 ||
        request->password_length == 0 ||
        request->password_length > 255) {
        return -1;
    }
    // +1 for null terminator '\0'
    request->username = malloc(request->username_length + 1);
    request->password = malloc(request->password_length + 1);


    if (request->username == NULL || request->password == NULL) {
        free(request->username);
        free(request->password);
        request->username = NULL;
        request->password = NULL;
        return -1;
    }

    if (recv_all(client_fd, request->username, request->username_length)
        != request->username_length) {
        free(request->username);
        free(request->password);
        request->username = NULL;
        request->password = NULL;
        return -1;
    }

    if (recv_all(client_fd, request->password, request->password_length)
        != request->password_length) {
        free(request->username);
        free(request->password);
        request->username = NULL;
        request->password = NULL;
        return -1;
    }

    request->username[request->username_length] = '\0';
    request->password[request->password_length] = '\0';

    return 0;
}

void free_login_request(LoginRequest *request) {
    free(request->username);
    free(request->password);

    request->username = NULL;
    request->password = NULL;
}
// ResponseCode accepts one of our named return codes
int send_response(int client_fd, ResponseCode code) {
    // convert the code into a uint8_t because protocol specifies a one byte response
    uint8_t response = (uint8_t)code;
    // send_all() transmits that byte. 
    ssize_t sent = send_all(client_fd, &response, sizeof(response));
    // return -1 if transmission fails
    if (sent != (ssize_t)sizeof(response)) {
        return -1;
    }
    // return 0 on success 
    return 0;
}

int send_data_response(int client_fd, ResponseCode code,
                       const uint8_t *data, uint16_t data_length) {

    // Error responses contain only the return code.
    if (code != RESPONSE_SUCCESS) {
        return send_response(client_fd, code);
    }

    // Build the 3-byte response header.
    uint8_t header[3];

    header[0] = (uint8_t)code;

    // Encode data length as a big-endian uint16.
    header[1] = (uint8_t)(data_length >> 8);
    header[2] = (uint8_t)(data_length & 0xFF);

    // Send the response header.
    if (send_all(client_fd, header, sizeof(header))
        != (ssize_t)sizeof(header)) {
        return -1;
    }

    // Send the data, if there is any.
    if (data_length > 0) {
        if (send_all(client_fd, data, data_length)
            != (ssize_t)data_length) {
            return -1;
        }
    }

    return 0;
}

int read_string(int client_fd, uint16_t length, char **result) {
    // Reject empty strings.
    if (length == 0) {
        return -1;
    }

    // Allocate space for the characters plus '\0'.
    char *string = malloc((size_t)length + 1);

    if (string == NULL) {
        return -1;
    }

    // Receive the string bytes.
    if (recv_all(client_fd, string, length) != (ssize_t)length) {
        free(string);
        return -1;
    }

    // Convert received bytes into a C string.
    string[length] = '\0';

    // Give the allocated string back to the caller.
    *result = string;

    return 0;
}

int read_list_request(int client_fd, ListRequest *request) {
    uint8_t padding[3];

    // Read the first 3 padding bytes.
    if (recv_all(client_fd, padding, sizeof(padding))
        != (ssize_t)sizeof(padding)) {
        return -1;
    }

    // Read the 4-byte session ID.
    if (read_u32(client_fd, &request->session_id) != 0) {
        return -1;
    }

    // Read the 2-byte location name length.
    uint16_t name_length;

    if (read_u16(client_fd, &name_length) != 0) {
        return -1;
    }

    // Location names are limited to 1-32 characters.
    if (name_length == 0 || name_length > 32) {
        return -1;
    }

    // Read the remaining 2 padding bytes.
    uint8_t remaining_padding[2];

    if (recv_all(client_fd, remaining_padding, sizeof(remaining_padding))
        != (ssize_t)sizeof(remaining_padding)) {
        return -1;
    }

    // Finally, read the actual location name.
    if (read_string(client_fd, name_length, &request->location_name) != 0) {
        return -1;
    }

    return 0;
}

void free_list_request(ListRequest *request) {
    free(request->location_name);
    request->location_name = NULL;
}

int read_search_request(int client_fd, SearchRequest *request) {
    uint8_t padding[3];
    uint8_t extra_padding[2];
    uint16_t string_length;

    request->search_string = NULL;

    if (recv_all(client_fd, padding, 3) != 3)
        return 0;

    if (read_u32(client_fd, &request->session_id) != 1)
        return 0;

    if (read_u16(client_fd, &string_length) != 1)
        return 0;

    if (recv_all(client_fd, extra_padding, 2) != 2)
        return 0;

    if (string_length == 0 || string_length > 255)
        return 0;

    if (read_string(client_fd, string_length, &request->search_string) != 1)
        return 0;

    return 1;
}

void free_search_request(SearchRequest *request) {
    free(request->search_string);
    request->search_string = NULL;
}
