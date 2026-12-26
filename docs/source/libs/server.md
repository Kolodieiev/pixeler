### Вебсервери (`server/`)

У каталозі `src/lib/server/` доступні три HTTP-модулі:
* **`HttpServer`** (`lib/server/HttpServer/HttpServer.h`) — простий синхронний HTTP-сервер (обслуговує одного клієнта за раз, підтримує `GET`, `POST` та завантаження файлів).
* **`FileServer`** (`lib/server/FileServer/FileServer.h`) — фоновий файловий сервер на Core 0 (`SERVER_MODE_RECEIVE`, `SERVER_MODE_SEND`, `SERVER_MODE_SEND_FILE`; працює у наявній мережі Wi-Fi або піднімає власну точку доступу).
* **[`CameraServer`](server/camera_server.md)** (`lib/server/CameraServer/CameraServer.h`) — незалежний від апаратури камери вебінтерфейс перегляду, збереження фото/відео та керування поверх `HttpServer`.

```{toctree}
:maxdepth: 1
:hidden:

server/camera_server.md
```
