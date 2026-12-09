#pragma once
#include <cstddef>
#include <esp_err.h>
#include <string>

struct httpd_req;

namespace Ms42Wifi::Detail {
void randomHex(char* out, std::size_t n);
void quote(std::string& json, const char* value);
esp_err_t jsonReply(httpd_req* req, const std::string& json, const char* result = "200 OK");
bool validSession(httpd_req* req);
}
