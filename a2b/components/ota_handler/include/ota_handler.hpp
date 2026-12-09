#pragma once

namespace OtaHandler
{
    bool checkForUpdate();

    bool update(
        const char *firmwareUrl
    );
}
