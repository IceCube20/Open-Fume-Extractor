#pragma once

#ifndef OFE_WEB_HTTPS_ENABLE
// Production builds stay on HTTP; HTTPS remains an explicit experimental opt-in.
#define OFE_WEB_HTTPS_ENABLE 0
#endif
#if OFE_WEB_HTTPS_ENABLE != 0 && OFE_WEB_HTTPS_ENABLE != 1
#error "OFE_WEB_HTTPS_ENABLE must be 0 or 1"
#endif
#if OFE_WEB_HTTPS_ENABLE
#define OFE_WEB_ORIGIN_PREFIX "https://"
#define OFE_WEB_MDNS_SERVICE "https"
constexpr unsigned OFE_WEB_PUBLIC_PORT = 443;
constexpr unsigned OFE_WEB_INTERNAL_PORT = 18080;
#else
#define OFE_WEB_ORIGIN_PREFIX "http://"
#define OFE_WEB_MDNS_SERVICE "http"
constexpr unsigned OFE_WEB_PUBLIC_PORT = 80;
#endif
