#ifndef ZYTRA_ROUTER_H
#define ZYTRA_ROUTER_H

#include <stdbool.h>

#include "zytra/http.h"

typedef struct {
  int estado;
  const char *tipo_contenido;
  const char *cuerpo;
  const char *ubicacion;
  const char *cabeceras_extra;
  bool liberar_tipo_contenido;
  bool liberar_cuerpo;
  bool liberar_ubicacion;
  bool liberar_cabeceras_extra;
} zytra_respuesta;

typedef bool (*zytra_router_handler_fn)(void *datos_handler,
                                        const zytra_http_request *request,
                                        zytra_respuesta *respuesta);
typedef void (*zytra_router_handler_cleanup_fn)(void *datos_handler);

void zytra_respuesta_inicializar(zytra_respuesta *respuesta);
void zytra_respuesta_liberar(zytra_respuesta *respuesta);
bool zytra_respuesta_establecer(zytra_respuesta *respuesta, int estado,
                                const char *tipo_contenido,
                                const char *cuerpo);
void zytra_respuesta_establecer_prestada(zytra_respuesta *respuesta, int estado,
                                         const char *tipo_contenido,
                                         const char *cuerpo);

bool zytra_router_agregar(const char *metodo, const char *ruta,
                          const char *cuerpo, const char *tipo_contenido,
                          int estado);
bool zytra_router_agregar_handler(const char *metodo, const char *ruta,
                                  zytra_router_handler_fn handler,
                                  void *datos_handler,
                                  zytra_router_handler_cleanup_fn cleanup);
bool zytra_router_resolver(const char *metodo, const char *ruta,
                           const zytra_http_request *request,
                           zytra_respuesta *respuesta);
void zytra_router_limpiar(void);

#endif
