#pragma once

// Web page to choose the WiFi network: GET / (index.html from Storage),
// GET /scan (networks found at start), POST /connect (saves the credentials
// and restarts the board). Any other URL redirects to portalUrl.
namespace WebPortal
{
    // portalUrl: address of the page, e.g. "http://192.168.4.1/". The
    // pointer is kept, so it must stay valid.
    void start(const char *portalUrl);
}
