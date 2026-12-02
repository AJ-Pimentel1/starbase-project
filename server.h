#ifndef SERVER_H
#define SERVER_H

#include <sys/types.h>
#include <stddef.h>

int create_server_socket(const char *port);
int accept_client(int server_fd);

ssize_t recv_all(int socket_fd, void *buffer, size_t length);
ssize_t send_all(int socket_fd, const void *buffer, size_t length);

#endif
