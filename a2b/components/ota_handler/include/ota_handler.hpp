#pragma once

namespace OtaHandler
{
    // Descarga e instala el firmware de firmwareUrl (HTTPS) y reinicia el
    // ESP32 con el. Si va bien no vuelve; devuelve false si falla.
    bool update(const char *firmwareUrl);
}
