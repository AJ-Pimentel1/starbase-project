#include "protocol.h"
#include "server.h"
#include "graph.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdint.h>
// instead of writing case 0x01 we can write case OP_LOGIN which makes
// the code easier to maintain
enum Opcode {
    OP_LOGIN        = 0x01,
    OP_REGISTER     = 0x02,
    OP_ADMIN_ADD    = 0x03,
    OP_USER_DEL     = 0x04,
    OP_USER_PASS    = 0x05,
    OP_LIST         = 0x06,
    OP_SEARCH       = 0x07,
    OP_ROUTE        = 0x08,
    OP_LINK_ADD     = 0x09,
    OP_LINK_DEL     = 0x0A,
    OP_LOCATION_ADD = 0x0B,
    OP_LOCATION_DEL = 0x0C
};

void handle_list_request(int client_fd, Map *map, ListRequest *request) {

    // Find the requested location by name.
    Node *source = NULL;

    for (size_t i = 0; i < map->count; i++) {
        if (strcmp(map->nodes[i].name, request->location_name) == 0) {
            source = &map->nodes[i];
            break;
        }
    }

    // The requested location doesn't exist.
    if (source == NULL) {
        send_response(client_fd, RESPONSE_NOT_FOUND);
        return;
    }

    // Calculate how much memory we need for the response.
    size_t data_length = 0;

    for (size_t i = 0; i < source->links.count; i++) {

        Link *link = &source->links.links[i];

        Node *destination = find_node(map, link->destination_id);

        if (destination == NULL) {
            send_response(client_fd, RESPONSE_GENERIC_ERROR);
            return;
        }

        data_length += strlen(destination->name);

        // Add one byte for the null separator between names.
        if (i > 0) {
            data_length++;
        }
    }

    // The protocol uses a uint16_t for data length.
    if (data_length > UINT16_MAX) {
        send_response(client_fd, RESPONSE_GENERIC_ERROR);
        return;
    }

    // Allocate our response buffer.
    uint8_t *data = NULL;

    if (data_length > 0) {
        data = malloc(data_length);

        if (data == NULL) {
            send_response(client_fd, RESPONSE_GENERIC_ERROR);
            return;
        }
    }

    // Populate the buffer with destination names.
    size_t offset = 0;

    for (size_t i = 0; i < source->links.count; i++) {

        Link *link = &source->links.links[i];

        Node *destination = find_node(map, link->destination_id);

        if (i > 0) {
            data[offset++] = '\0';
        }

        size_t name_length = strlen(destination->name);

        memcpy(data + offset, destination->name, name_length);

        offset += name_length;
    }

    // Send the response to the client.
    send_data_response(
        client_fd,
        RESPONSE_SUCCESS,
        data,
        (uint16_t)data_length
    );

    free(data);
}

void handle_search_request(
    int client_fd,
    Map *map,
    SearchRequest *request
) {
    size_t match_count = 0;

    // Find all locations matching the search term.
    Node **matches = search_locations(
        map,
        request->search_string,
        &match_count
    );

    // A NULL result with a nonempty map indicates allocation failure.
    if (matches == NULL && map->count > 0) {
        send_response(client_fd, RESPONSE_GENERIC_ERROR);
        return;
    }

    // Calculate the total size of the response data.
    size_t data_length = 0;

    for (size_t i = 0; i < match_count; i++) {
        data_length += strlen(matches[i]->name);

        // Add one byte for the null separator between names.
        if (i < match_count - 1) {
            data_length++;
        }
    }

    // The protocol uses a uint16_t for the data length.
    if (data_length > UINT16_MAX) {
        free(matches);
        send_response(client_fd, RESPONSE_GENERIC_ERROR);
        return;
    }

    // Allocate the response buffer.
    char *data = NULL;

    if (data_length > 0) {
        data = malloc(data_length);

        if (data == NULL) {
            free(matches);
            send_response(client_fd, RESPONSE_GENERIC_ERROR);
            return;
        }
    }

    // Copy each matching location name into the response buffer.
    size_t offset = 0;

    for (size_t i = 0; i < match_count; i++) {
        size_t name_length = strlen(matches[i]->name);

        memcpy(data + offset, matches[i]->name, name_length);
        offset += name_length;

        // Separate names with null bytes.
        if (i < match_count - 1) {
            data[offset] = '\0';
            offset++;
        }
    }

    // Send the response.
    send_data_response(
        client_fd,
        RESPONSE_SUCCESS,
        (const uint8_t *)data,
        (uint16_t)data_length
    );

    // Free the allocated memory.
    free(data);
    free(matches);
}


// switch evaluates opcode and jumps to matching case. without the break, execution falls 
// into next case. default case catches anything that doesnt match a defined opcode. 
void dispatch_opcode(int client_fd, uint8_t opcode, Map *map){

    switch (opcode) {

        case OP_LOGIN: {
            LoginRequest request = {0};

            if (read_login_header(client_fd, &request) != 0) {
                printf("Failed to parse login header.\n");
                break;
            }

            if (read_login_credentials(client_fd, &request) != 0) {
                printf("Failed to read login credentials.\n");
                free_login_request(&request);
                break;
            }

            printf("Received login from: %s\n", request.username);

            send_response(client_fd, RESPONSE_SUCCESS);

            free_login_request(&request);
            break;
        }

        case OP_REGISTER:
            printf("Request: REGISTER\n");
            break;

        case OP_ADMIN_ADD:
            printf("Request: ADMIN_ADD\n");
            break;

        case OP_USER_DEL:
            printf("Request: USER_DEL\n");
            break;

        case OP_USER_PASS:
            printf("Request: USER_PASS\n");
            break;

        case OP_LIST: {
            ListRequest request = {0};

            if (read_list_request(client_fd, &request) != 0) {
                printf("Failed to parse LIST request.\n");
                free_list_request(&request);
                send_response(client_fd, RESPONSE_INVALID_REQUEST);
                break;
            }

            printf("LIST request received!\n");
            printf("Session ID: %u\n", request.session_id);
            printf("Location: %s\n", request.location_name);

            handle_list_request(client_fd, map, &request);

            free_list_request(&request);
            break;
        }

        case OP_SEARCH: {
            SearchRequest request;

            if (read_search_request(client_fd, &request) != 0) {
                send_response(client_fd, RESPONSE_INVALID_REQUEST);
                break;
            }

            handle_search_request(client_fd, map, &request);

            free_search_request(&request);
            break;
        }

        case OP_ROUTE:
            printf("Request: ROUTE\n");
            break;

        case OP_LINK_ADD:
            printf("Request: LINK_ADD\n");
            break;

        case OP_LINK_DEL:
            printf("Request: LINK_DEL\n");
            break;

        case OP_LOCATION_ADD:
            printf("Request: LOCATION_ADD\n");
            break;

        case OP_LOCATION_DEL:
            printf("Request: LOCATION_DEL\n");
            break;

        default:
            printf("Error: Unknown opcode 0x%02X\n", opcode);
            break;
    }
}

int main(void) {

    Map map = {0};

    if (!load_map("maps/large_map", &map)) {
        fprintf(stderr, "Failed to load map.\n");
        return 1;
    }

    printf("Map loaded successfully: %zu locations.\n", map.count);

    int server_fd = create_server_socket("1337");

    if (server_fd == -1) {
        free_map(&map);
        return 1;
    }

    printf("Server listening on port 1337...\n");

    int client_fd = accept_client(server_fd);

    if (client_fd != -1) {

        uint8_t opcode;

        ssize_t result = recv_all(client_fd, &opcode, sizeof(opcode));

        if (result == 1) {
            dispatch_opcode(client_fd, opcode, &map);
        } else {
            printf("Failed to receive opcode or client disconnected.\n");
        }

        close(client_fd);
    }

    close(server_fd);
    free_map(&map);

    return 0;
}

