#ifndef ZYTRA_STATIC_H
#define ZYTRA_STATIC_H

#include <stdbool.h>
#include <stddef.h>

bool zytra_static_montar(const char *prefijo, const char *directorio);
bool zytra_static_resolver(const char *ruta, char *salida, size_t tamano_salida);
const char *zytra_static_tipo_contenido(const char *ruta);
void zytra_static_limpiar(void);

#endif
