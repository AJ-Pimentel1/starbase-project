
#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>

typedef struct {
    uint16_t username_length;
    uint16_t password_length;
    char *username;
    char *password;
} LoginRequest;

typedef struct {
    uint32_t session_id;
    char *location_name;
} ListRequest;

typedef struct {
    uint32_t session_id;
    char *search_string;
} SearchRequest;

int read_list_request(int client_fd, ListRequest *request);
void free_list_request(ListRequest *request);

typedef enum {
    RESPONSE_SUCCESS             = 0x00,
    RESPONSE_INVALID_CREDENTIALS = 0x01,
    RESPONSE_INVALID_SESSION     = 0x02,
    RESPONSE_NOT_FOUND           = 0x03,
    RESPONSE_PERMISSION_ERROR    = 0x04,
    RESPONSE_INVALID_REQUEST     = 0x05,
    RESPONSE_UNREACHABLE         = 0x06,
    RESPONSE_ALREADY_EXISTS      = 0x07,
    RESPONSE_GENERIC_ERROR       = 0xFF
} ResponseCode;

int read_login_header(int client_fd, LoginRequest *request);
int read_login_credentials(int client_fd, LoginRequest *request);
void free_login_request(LoginRequest *request);
int send_response(int client_fd, ResponseCode code);
int send_data_response(int client_fd, ResponseCode code,
                       const uint8_t *data, uint16_t data_length);

int read_u16(int client_fd, uint16_t *value);
int read_u32(int client_fd, uint32_t *value);

int read_string(int client_fd, uint16_t length, char **result);

int read_search_request(int client_fd, SearchRequest *request);
void free_search_request(SearchRequest *request);


#endif


