# Zytra
Zytra es una libreria nativa para [Latino](https://github.com/lenguaje-latino/latino) escrita en C.

Actualmente incluye:

- servidor HTTP basico
- router con respuestas estaticas y handlers de Latino
- montaje de archivos estaticos
- parseo de `Content-Type` y `application/json`
- acceso a `req.headers` y `req.cookies`
- helpers para construir respuestas HTTP desde Latino

## Requisitos

### Windows

- [Latino](https://github.com/lenguaje-latino/latino) instalado
- [CMake](https://cmake.org/download/)
- MinGW con `mingw32-make`
- `gendef` y `dlltool` disponibles en `PATH` cuando se compila con GNU

La configuracion por defecto asume esta instalacion de Latino:

```text
C:\Program Files\Latino
```

Rutas usadas por CMake:

- `LATINO_PATH=C:/Program Files/Latino`
- `LATINO_LIBC=C:/Program Files/Latino/lib`
- `LATINO_INCLUDE=C:/Program Files/Latino/include`

## Compilacion En Windows

### Opcion 1: CMake directo

Desde la raiz del proyecto:

```powershell
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
```

Si tu instalacion de Latino esta en otra ruta:

```powershell
cmake -S . -B build -G "MinGW Makefiles" `
  -DLATINO_PATH="D:/Latino" `
  -DLATINO_LIBC="D:/Latino/lib" `
  -DLATINO_INCLUDE="D:/Latino/include" `
  -DCMAKE_INSTALL_PREFIX="D:/Latino"
cmake --build build
```

### Opcion 2: Makefile raiz

El proyecto incluye un `Makefile` de conveniencia que envuelve a CMake:

```bash
make build
```

Tambien puedes usar:

- `make configure`
- `make install`
- `make clean`
- `make distclean`
- `make rebuild`

## Instalacion En Windows

Para instalar usando CMake:

```powershell
cmake --build build --target install
```

O con el `Makefile`:

```bash
make install
```

Si Latino esta instalado en `Program Files`, normalmente necesitas abrir la terminal con permisos de administrador para instalar.

### Ubicacion Del DLL

En esta instalacion de Latino para Windows, el modulo que carga `incluir("libzytra")` debe quedar en la raiz del interprete:

```text
C:\Program Files\Latino\latino-libzytra.dll
```

No en `bin/`.

## Artefactos Generados

En Windows el build genera principalmente:

- `build/latino-libzytra.dll`
- `build/liblatino.dll.a` cuando se genera la import library para MinGW

## Uso Basico

Incluye la libreria desde Latino con:

```latino
incluir("libzytra")
```

## Ejemplo Minimo

Archivo de ejemplo:

```latino
incluir("libzytra")

funcion inicio(req)
  retorno "<h1>Hola desde un handler Zytra</h1>"
fin

funcion salud(req)
  retorno zytra.ok({ok: verdadero})
fin

zytra.limpiar()
zytra.ruta("GET", "/", inicio)
zytra.ruta("GET", "/salud", salud)
zytra.escuchar("8081")
```

Ejecutar:

```powershell
latino ejemplo.lat
```

Luego abrir:

- `http://127.0.0.1:8081/`
- `http://127.0.0.1:8081/salud`

## API Actual

### Rutas

Respuesta fija:

```latino
zytra.ruta("GET", "/hola", "Hola mundo", "text/plain; charset=utf-8")
```

Respuesta fija JSON a partir de un objeto:

```latino
zytra.ruta("GET", "/salud", {ok: verdadero})
```

Handler de Latino:

```latino
funcion inicio(req)
  retorno zytra.ok({mensaje: "hola"})
fin

zytra.ruta("GET", "/", inicio)
```

Limpiar rutas:

```latino
zytra.limpiar()
```

Escuchar en un puerto:

```latino
zytra.escuchar("8081")
```

Nota: por compatibilidad con el runtime actual de Latino en Windows, pasar el puerto como cadena es la opcion mas segura.

### Archivos Estaticos

Montar un directorio:

```latino
zytra.estatico("/public", "./public")
```

## Request En Handlers

El handler recibe un diccionario `req` con informacion parseada del request.

Campos disponibles:

- `req.metodo` y `req.method`
- `req.ruta` y `req.path`
- `req.ruta_normalizada` y `req.normalized_path`
- `req.version`
- `req.tipo_contenido` y `req.content_type`
- `req.cuerpo` y `req.body`
- `req.longitud_cuerpo` y `req.content_length`
- `req.tiene_json` y `req.has_json`
- `req.json`
- `req.cabeceras` y `req.headers`
- `req.cookies`

Ejemplo:

```latino
funcion perfil(req)
  retorno zytra.ok({
    metodo: req.metodo,
    agente: req.headers["User-Agent"],
    sesion: req.cookies["sesion"]
  })
fin
```

## JSON

Si el request llega con `Content-Type: application/json`, Zytra parsea el cuerpo y lo expone en `req.json`.

Ejemplo:

```latino
funcion crear(req)
  retorno zytra.creado({
    recibido: req.json
  })
fin
```

## Helpers De Respuesta

### Respuestas basicas

```latino
retorno zytra.ok({ok: verdadero})
retorno zytra.creado({id: 10})
retorno zytra.no_encontrado({error: "no encontrado"})
retorno zytra.error({error: "fallo interno"})
retorno zytra.error(422, {error: "datos invalidos"})
retorno zytra.json({items: [1, 2, 3]})
retorno zytra.json(202, {proceso: "pendiente"})
```

### Redireccion

```latino
retorno zytra.redirigir("/login")
retorno zytra.redirigir(301, "/nueva-ruta")
retorno zytra.redirigir(302, "/inicio", "Redirigiendo...")
```

## Respuesta Explicita

Tambien puedes retornar un diccionario con forma de respuesta HTTP:

```latino
retorno {
  estado: 200,
  tipo: "application/json; charset=utf-8",
  cuerpo: {ok: verdadero}
}
```

Claves soportadas:

- `estado` o `status`
- `tipo` o `content_type`
- `cuerpo` o `body`
- `ubicacion` o `location`
- `headers`
- `cookies`

### Headers personalizados

```latino
retorno {
  estado: 200,
  headers: {
    "X-App": "zytra",
    "Cache-Control": "no-store"
  },
  cuerpo: {ok: verdadero}
}
```

### Cookies

Cookies simples:

```latino
retorno {
  estado: 200,
  cookies: {
    sesion: "abc123",
    tema: "oscuro"
  },
  cuerpo: {ok: verdadero}
}
```

Cookies avanzadas:

```latino
retorno {
  estado: 200,
  cookies: [
    {
      nombre: "sesion",
      valor: "abc123",
      path: "/",
      http_only: verdadero,
      secure: verdadero,
      same_site: "Lax"
    }
  ],
  cuerpo: {ok: verdadero}
}
```

## Notas

- El proyecto esta orientado principalmente al flujo de Windows con CMake + MinGW.
- El modulo cargado por Latino en Windows es `latino-libzytra.dll`, pero en Latino se importa con `incluir("libzytra")`.
- Si cambias el codigo del modulo, recompila y vuelve a copiar o instalar el DLL antes de ejecutar `latino`.

## Archivo De Referencia

Puedes ver un ejemplo funcional en `ejemplo.lat`.
