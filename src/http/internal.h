#ifndef ZYTRA_HTTP_INTERNAL_H
#define ZYTRA_HTTP_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#define ZYTRA_STRICMP _stricmp
#define ZYTRA_STRNICMP _strnicmp
typedef SOCKET zytra_socket_t;
#define ZYTRA_INVALID_SOCKET INVALID_SOCKET
#define zytra_close_socket closesocket
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#define ZYTRA_STRICMP strcasecmp
#define ZYTRA_STRNICMP strncasecmp
typedef int zytra_socket_t;
#define ZYTRA_INVALID_SOCKET (-1)
#define zytra_close_socket close
#endif

#include "zytra/http.h"

#define ZYTRA_MAX_ROUTES 128
#define ZYTRA_MAX_STATIC_MOUNTS 16
#define ZYTRA_MAX_METHOD_LEN 16
#define ZYTRA_MAX_PATH_LEN 1024
#define ZYTRA_MAX_VERSION_LEN 32
#define ZYTRA_MAX_CONTENT_TYPE_LEN 128
#define ZYTRA_REQUEST_BUFFER 16384
#define ZYTRA_RESPONSE_CHUNK 8192
#define ZYTRA_BACKLOG 16

char *zytra_strdup(const char *texto);
char *zytra_normalizar_prefijo(const char *prefijo);
void zytra_normalizar_ruta_peticion(const char *ruta_entrada, char *ruta_salida,
                                    size_t tamano_salida);
bool zytra_comienza_con(const char *texto, const char *prefijo);
bool zytra_ruta_invalida(const char *ruta);

#endif
