#pragma once

namespace OtaHandler
{
    // Comprueba el firmware de firmwareUrl (HTTPS): si su version es
    // distinta de la instalada lo descarga, lo instala y reinicia el ESP32
    // con el (no vuelve). Devuelve false si ya es la misma version o si
    // falla.
    bool update(const char *firmwareUrl);
}
