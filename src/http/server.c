#include "internal.h"
#include "zytra/http.h"
#include "zytra/router.h"
#include "zytra/static.h"

static const char *zytra_estado_texto(int estado) {
  switch (estado) {
    case 200:
      return "OK";
    case 201:
      return "Created";
    case 301:
      return "Moved Permanently";
    case 302:
      return "Found";
    case 303:
      return "See Other";
    case 400:
      return "Bad Request";
    case 404:
      return "Not Found";
    case 405:
      return "Method Not Allowed";
    case 422:
      return "Unprocessable Entity";
    case 500:
      return "Internal Server Error";
    default:
      return "OK";
  }
}

static bool zytra_enviar_todo(zytra_socket_t socket_fd, const void *buffer,
                              size_t longitud) {
  const char *cursor = (const char *)buffer;
  size_t enviados = 0;

  while (enviados < longitud) {
#ifdef _WIN32
    int resultado = send(socket_fd, cursor + enviados,
                         (int)(longitud - enviados), 0);
#else
    ssize_t resultado = send(socket_fd, cursor + enviados,
                             longitud - enviados, 0);
#endif
    if (resultado <= 0) {
      return false;
    }
    enviados += (size_t)resultado;
  }

  return true;
}

static bool zytra_responder_texto(zytra_socket_t cliente, int estado,
                                  const char *tipo_contenido,
                                  const char *cuerpo,
                                  const char *ubicacion,
                                  const char *cabeceras_extra) {
  char cabecera[1024];
  size_t longitud_cuerpo = cuerpo == NULL ? 0 : strlen(cuerpo);

  if (ubicacion != NULL && *ubicacion != '\0') {
    snprintf(cabecera, sizeof(cabecera),
             "HTTP/1.1 %d %s\r\n"
             "Content-Type: %s\r\n"
             "Content-Length: %zu\r\n"
             "Location: %s\r\n"
             "%s"
             "Connection: close\r\n"
             "\r\n",
             estado, zytra_estado_texto(estado),
             tipo_contenido == NULL ? "text/plain; charset=utf-8"
                                    : tipo_contenido,
             longitud_cuerpo, ubicacion,
             cabeceras_extra == NULL ? "" : cabeceras_extra);
  } else {
    snprintf(cabecera, sizeof(cabecera),
             "HTTP/1.1 %d %s\r\n"
             "Content-Type: %s\r\n"
             "Content-Length: %zu\r\n"
             "%s"
             "Connection: close\r\n"
             "\r\n",
             estado, zytra_estado_texto(estado),
             tipo_contenido == NULL ? "text/plain; charset=utf-8"
                                    : tipo_contenido,
             longitud_cuerpo,
             cabeceras_extra == NULL ? "" : cabeceras_extra);
  }
  if (!zytra_enviar_todo(cliente, cabecera, strlen(cabecera))) {
    return false;
  }
  if (longitud_cuerpo > 0) {
    return zytra_enviar_todo(cliente, cuerpo, longitud_cuerpo);
  }
  return true;
}

static bool zytra_responder_archivo(zytra_socket_t cliente,
                                    const char *ruta_archivo) {
  FILE *archivo;
  long tamano;
  char cabecera[1024];
  char buffer[ZYTRA_RESPONSE_CHUNK];
  size_t leidos;

  archivo = fopen(ruta_archivo, "rb");
  if (archivo == NULL) {
    return false;
  }
  if (fseek(archivo, 0, SEEK_END) != 0) {
    fclose(archivo);
    return false;
  }
  tamano = ftell(archivo);
  if (tamano < 0) {
    fclose(archivo);
    return false;
  }
  rewind(archivo);

  snprintf(cabecera, sizeof(cabecera),
           "HTTP/1.1 200 OK\r\n"
           "Content-Type: %s\r\n"
           "Content-Length: %ld\r\n"
           "Connection: close\r\n"
           "\r\n",
           zytra_static_tipo_contenido(ruta_archivo), tamano);
  if (!zytra_enviar_todo(cliente, cabecera, strlen(cabecera))) {
    fclose(archivo);
    return false;
  }

  while ((leidos = fread(buffer, 1, sizeof(buffer), archivo)) > 0) {
    if (!zytra_enviar_todo(cliente, buffer, leidos)) {
      fclose(archivo);
      return false;
    }
  }

  fclose(archivo);
  return true;
}

static void zytra_request_inicializar(zytra_http_request *request) {
  if (request == NULL) {
    return;
  }
  memset(request, 0, sizeof(*request));
}

static void zytra_request_campos_liberar(zytra_http_campo *campos,
                                         size_t cantidad) {
  size_t indice;

  if (campos == NULL) {
    return;
  }

  for (indice = 0; indice < cantidad; indice++) {
    free(campos[indice].nombre);
    free(campos[indice].valor);
  }
  free(campos);
}

static void zytra_request_liberar(zytra_http_request *request) {
  if (request == NULL) {
    return;
  }
  zytra_request_campos_liberar(request->headers, request->cantidad_headers);
  zytra_request_campos_liberar(request->cookies, request->cantidad_cookies);
  zytra_json_liberar(&request->json);
  memset(request, 0, sizeof(*request));
}

static const char *zytra_saltar_espacios(const char *texto) {
  while (texto != NULL && (*texto == ' ' || *texto == '\t')) {
    texto++;
  }
  return texto;
}

static void zytra_trim_copia(const char *inicio, size_t longitud, char *salida,
                             size_t tamano_salida) {
  while (longitud > 0 && (*inicio == ' ' || *inicio == '\t')) {
    inicio++;
    longitud--;
  }
  while (longitud > 0 &&
         (inicio[longitud - 1] == ' ' || inicio[longitud - 1] == '\t')) {
    longitud--;
  }
  if (salida == NULL || tamano_salida == 0) {
    return;
  }
  if (longitud >= tamano_salida) {
    longitud = tamano_salida - 1;
  }
  memcpy(salida, inicio, longitud);
  salida[longitud] = '\0';
}

static char *zytra_trim_dup(const char *inicio, size_t longitud) {
  char *salida;

  while (longitud > 0 && (*inicio == ' ' || *inicio == '\t')) {
    inicio++;
    longitud--;
  }
  while (longitud > 0 &&
         (inicio[longitud - 1] == ' ' || inicio[longitud - 1] == '\t')) {
    longitud--;
  }

  salida = (char *)malloc(longitud + 1);
  if (salida == NULL) {
    return NULL;
  }
  if (longitud > 0) {
    memcpy(salida, inicio, longitud);
  }
  salida[longitud] = '\0';
  return salida;
}

static bool zytra_request_agregar_campo(zytra_http_campo **campos,
                                        size_t *cantidad,
                                        const char *nombre,
                                        size_t nombre_len,
                                        const char *valor,
                                        size_t valor_len) {
  zytra_http_campo *nuevos;
  char *nombre_dup;
  char *valor_dup;

  if (campos == NULL || cantidad == NULL || nombre == NULL || valor == NULL) {
    return false;
  }

  nombre_dup = zytra_trim_dup(nombre, nombre_len);
  valor_dup = zytra_trim_dup(valor, valor_len);
  if (nombre_dup == NULL || valor_dup == NULL) {
    free(nombre_dup);
    free(valor_dup);
    return false;
  }

  nuevos = (zytra_http_campo *)realloc(*campos, (*cantidad + 1) * sizeof(*nuevos));
  if (nuevos == NULL) {
    free(nombre_dup);
    free(valor_dup);
    return false;
  }

  *campos = nuevos;
  (*campos)[*cantidad].nombre = nombre_dup;
  (*campos)[*cantidad].valor = valor_dup;
  (*cantidad)++;
  return true;
}

static bool zytra_request_parsear_cookie_header(zytra_http_request *request,
                                                const char *valor,
                                                size_t valor_len) {
  const char *cursor = valor;
  const char *fin = valor + valor_len;

  while (cursor < fin) {
    const char *token_fin;
    const char *igual;

    while (cursor < fin &&
           (*cursor == ' ' || *cursor == '\t' || *cursor == ';')) {
      cursor++;
    }
    if (cursor >= fin) {
      break;
    }

    token_fin = cursor;
    while (token_fin < fin && *token_fin != ';') {
      token_fin++;
    }

    igual = memchr(cursor, '=', (size_t)(token_fin - cursor));
    if (igual != NULL && igual > cursor) {
      if (!zytra_request_agregar_campo(&request->cookies,
                                       &request->cantidad_cookies, cursor,
                                       (size_t)(igual - cursor), igual + 1,
                                       (size_t)(token_fin - (igual + 1)))) {
        return false;
      }
    }

    cursor = token_fin;
  }

  return true;
}

static bool zytra_request_parsear_headers(const char *buffer,
                                          zytra_http_request *request) {
  const char *cursor;
  const char *fin_headers;

  if (buffer == NULL || request == NULL) {
    return false;
  }

  cursor = strstr(buffer, "\r\n");
  if (cursor == NULL) {
    return true;
  }
  cursor += 2;

  fin_headers = strstr(cursor, "\r\n\r\n");
  if (fin_headers == NULL) {
    fin_headers = buffer + strlen(buffer);
  }

  while (cursor < fin_headers && *cursor != '\0') {
    const char *fin_linea = strstr(cursor, "\r\n");
    const char *dos_puntos;
    if (fin_linea == NULL || fin_linea > fin_headers) {
      fin_linea = fin_headers;
    }
    if (fin_linea == cursor) {
      break;
    }

    dos_puntos = memchr(cursor, ':', (size_t)(fin_linea - cursor));
    if (dos_puntos != NULL) {
      const char *valor = zytra_saltar_espacios(dos_puntos + 1);
      size_t nombre_len = (size_t)(dos_puntos - cursor);
      size_t valor_len = (size_t)(fin_linea - valor);

      if (!zytra_request_agregar_campo(&request->headers,
                                       &request->cantidad_headers, cursor,
                                       nombre_len, valor, valor_len)) {
        return false;
      }

      if (nombre_len == 6 && ZYTRA_STRNICMP(cursor, "Cookie", 6) == 0 &&
          !zytra_request_parsear_cookie_header(request, valor, valor_len)) {
        return false;
      }
    }

    cursor = fin_linea;
    if (cursor < fin_headers && *cursor == '\r' && cursor[1] == '\n') {
      cursor += 2;
    }
  }

  return true;
}

static bool zytra_header_obtener(const char *buffer, const char *nombre,
                                 char *salida, size_t tamano_salida) {
  const char *cursor;
  size_t nombre_len;

  if (buffer == NULL || nombre == NULL || salida == NULL || tamano_salida == 0) {
    return false;
  }

  nombre_len = strlen(nombre);
  cursor = strstr(buffer, "\r\n");
  if (cursor == NULL) {
    return false;
  }
  cursor += 2;

  while (*cursor != '\0') {
    const char *fin_linea = strstr(cursor, "\r\n");
    const char *dos_puntos;
    if (fin_linea == NULL) {
      fin_linea = cursor + strlen(cursor);
    }
    if (fin_linea == cursor) {
      break;
    }
    dos_puntos = memchr(cursor, ':', (size_t)(fin_linea - cursor));
    if (dos_puntos != NULL) {
      size_t actual_len = (size_t)(dos_puntos - cursor);
      if (actual_len == nombre_len &&
          ZYTRA_STRNICMP(cursor, nombre, nombre_len) == 0) {
        const char *valor = zytra_saltar_espacios(dos_puntos + 1);
        zytra_trim_copia(valor, (size_t)(fin_linea - valor), salida,
                         tamano_salida);
        return true;
      }
    }
    if (*fin_linea == '\0') {
      break;
    }
    cursor = fin_linea + 2;
  }

  return false;
}

static bool zytra_content_type_es_json(const char *tipo_contenido) {
  static const char *json_type = "application/json";
  size_t json_len = 16;

  if (tipo_contenido == NULL || *tipo_contenido == '\0') {
    return false;
  }
  return ZYTRA_STRNICMP(tipo_contenido, json_type, json_len) == 0 &&
         (tipo_contenido[json_len] == '\0' || tipo_contenido[json_len] == ';' ||
          tipo_contenido[json_len] == ' ' || tipo_contenido[json_len] == '\t');
}

static bool zytra_parsear_json_request(zytra_http_request *request) {
  char *cuerpo;

  if (request == NULL || request->cuerpo == NULL || request->longitud_cuerpo == 0) {
    return false;
  }

  cuerpo = (char *)malloc(request->longitud_cuerpo + 1);
  if (cuerpo == NULL) {
    return false;
  }
  memcpy(cuerpo, request->cuerpo, request->longitud_cuerpo);
  cuerpo[request->longitud_cuerpo] = '\0';

  request->tiene_json = zytra_json_parse(cuerpo, &request->json);
  free(cuerpo);
  return request->tiene_json;
}

static bool zytra_parsear_request(char *buffer, size_t longitud_buffer,
                                  zytra_http_request *request) {
  char content_length_buffer[32];
  const char *separador;
  const char *cuerpo;
  size_t bytes_cuerpo;
  unsigned long content_length = 0;

  if (buffer == NULL || request == NULL) {
    return false;
  }

  zytra_request_inicializar(request);

  if (sscanf(buffer, "%15s %1023s %31s", request->metodo, request->ruta,
             request->version) != 3) {
    return false;
  }

  zytra_normalizar_ruta_peticion(request->ruta, request->ruta_normalizada,
                                 sizeof(request->ruta_normalizada));

  if (!zytra_request_parsear_headers(buffer, request)) {
    return false;
  }

  if (!zytra_header_obtener(buffer, "Content-Type", request->tipo_contenido,
                            sizeof(request->tipo_contenido))) {
    request->tipo_contenido[0] = '\0';
  }

  separador = strstr(buffer, "\r\n\r\n");
  if (separador == NULL) {
    request->cuerpo = NULL;
    request->longitud_cuerpo = 0;
    return true;
  }

  cuerpo = separador + 4;
  bytes_cuerpo = longitud_buffer - (size_t)(cuerpo - buffer);

  if (zytra_header_obtener(buffer, "Content-Length", content_length_buffer,
                           sizeof(content_length_buffer))) {
    char *fin = NULL;
    content_length = strtoul(content_length_buffer, &fin, 10);
    if (fin == content_length_buffer || *fin != '\0') {
      return false;
    }
    if (content_length > bytes_cuerpo) {
      return false;
    }
    request->longitud_cuerpo = (size_t)content_length;
  } else {
    request->longitud_cuerpo = bytes_cuerpo;
  }

  request->cuerpo = request->longitud_cuerpo > 0 ? cuerpo : NULL;

  if (request->longitud_cuerpo > 0 &&
      zytra_content_type_es_json(request->tipo_contenido) &&
      !zytra_parsear_json_request(request)) {
    return false;
  }

  return true;
}

static zytra_socket_t zytra_crear_servidor(int puerto) {
  zytra_socket_t servidor;
  struct sockaddr_in direccion;
  int reutilizar = 1;

  servidor = socket(AF_INET, SOCK_STREAM, 0);
  if (servidor == ZYTRA_INVALID_SOCKET) {
    return ZYTRA_INVALID_SOCKET;
  }

  setsockopt(servidor, SOL_SOCKET, SO_REUSEADDR,
             (const char *)&reutilizar, sizeof(reutilizar));

  memset(&direccion, 0, sizeof(direccion));
  direccion.sin_family = AF_INET;
  direccion.sin_addr.s_addr = htonl(INADDR_ANY);
  direccion.sin_port = htons((uint16_t)puerto);

  if (bind(servidor, (struct sockaddr *)&direccion, sizeof(direccion)) != 0) {
    zytra_close_socket(servidor);
    return ZYTRA_INVALID_SOCKET;
  }
  if (listen(servidor, ZYTRA_BACKLOG) != 0) {
    zytra_close_socket(servidor);
    return ZYTRA_INVALID_SOCKET;
  }

  return servidor;
}

#ifdef _WIN32
static bool zytra_inicializar_red(void) {
  WSADATA datos;
  return WSAStartup(MAKEWORD(2, 2), &datos) == 0;
}

static void zytra_finalizar_red(void) {
  WSACleanup();
}
#else
static bool zytra_inicializar_red(void) {
  return true;
}

static void zytra_finalizar_red(void) {
}
#endif

static void zytra_atender_cliente(zytra_socket_t cliente) {
  char buffer[ZYTRA_REQUEST_BUFFER];
  zytra_http_request request;
  zytra_respuesta respuesta;
  char ruta_archivo[ZYTRA_MAX_PATH_LEN * 2];
  int recibidos;

  zytra_respuesta_inicializar(&respuesta);
  zytra_request_inicializar(&request);

#ifdef _WIN32
  recibidos = recv(cliente, buffer, sizeof(buffer) - 1, 0);
#else
  recibidos = (int)recv(cliente, buffer, sizeof(buffer) - 1, 0);
#endif

  if (recibidos <= 0) {
    return;
  }

  buffer[recibidos] = '\0';
  if (!zytra_parsear_request(buffer, (size_t)recibidos, &request)) {
    zytra_responder_texto(cliente, 400, "text/plain; charset=utf-8",
                          "Solicitud invalida", NULL, NULL);
    zytra_respuesta_liberar(&respuesta);
    return;
  }

  if (zytra_ruta_invalida(request.ruta_normalizada)) {
    zytra_responder_texto(cliente, 400, "text/plain; charset=utf-8",
                          "Ruta invalida", NULL, NULL);
    zytra_respuesta_liberar(&respuesta);
    zytra_request_liberar(&request);
    return;
  }

  if (zytra_router_resolver(request.metodo, request.ruta_normalizada, &request,
                            &respuesta)) {
    zytra_responder_texto(cliente, respuesta.estado,
                          respuesta.tipo_contenido, respuesta.cuerpo,
                          respuesta.ubicacion, respuesta.cabeceras_extra);
    zytra_respuesta_liberar(&respuesta);
    zytra_request_liberar(&request);
    return;
  }

  if (zytra_static_resolver(request.ruta_normalizada, ruta_archivo, sizeof(ruta_archivo)) &&
      zytra_responder_archivo(cliente, ruta_archivo)) {
    zytra_respuesta_liberar(&respuesta);
    zytra_request_liberar(&request);
    return;
  }

  zytra_responder_texto(cliente, 404, "text/plain; charset=utf-8",
                        "No encontrado", NULL, NULL);
  zytra_respuesta_liberar(&respuesta);
  zytra_request_liberar(&request);
}

bool zytra_http_escuchar(int puerto) {
  zytra_socket_t servidor;

  if (puerto <= 0 || puerto > 65535) {
    return false;
  }
  if (!zytra_inicializar_red()) {
    return false;
  }

  servidor = zytra_crear_servidor(puerto);
  if (servidor == ZYTRA_INVALID_SOCKET) {
    zytra_finalizar_red();
    return false;
  }

  printf("Zytra escuchando en http://127.0.0.1:%d\n", puerto);
  fflush(stdout);

  for (;;) {
    zytra_socket_t cliente = accept(servidor, NULL, NULL);
    if (cliente == ZYTRA_INVALID_SOCKET) {
      break;
    }
    zytra_atender_cliente(cliente);
    zytra_close_socket(cliente);
  }

  zytra_close_socket(servidor);
  zytra_finalizar_red();
  return true;
}
