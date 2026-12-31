#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"
typedef void *httpd_handle_t;
typedef int httpd_err_code_t;
typedef struct { const char *uri; size_t content_len; } httpd_req_t;
typedef struct { bool lru_purge_enable; int stack_size; } httpd_config_t;
typedef struct { const char *uri; int method; esp_err_t (*handler)(httpd_req_t *); } httpd_uri_t;
#define HTTPD_DEFAULT_CONFIG() {0}
enum { HTTP_GET, HTTP_POST, HTTPD_404_NOT_FOUND, HTTPD_SOCK_ERR_TIMEOUT = -3 };
int httpd_req_recv(httpd_req_t *, char *, size_t);
esp_err_t httpd_resp_set_status(httpd_req_t *, const char *);
esp_err_t httpd_resp_set_type(httpd_req_t *, const char *);
esp_err_t httpd_resp_set_hdr(httpd_req_t *, const char *, const char *);
esp_err_t httpd_resp_sendstr(httpd_req_t *, const char *);
esp_err_t httpd_resp_send(httpd_req_t *, const char *, int);
esp_err_t httpd_req_get_hdr_value_str(httpd_req_t *, const char *, char *, size_t);
esp_err_t httpd_start(httpd_handle_t *, const httpd_config_t *);
esp_err_t httpd_stop(httpd_handle_t);
esp_err_t httpd_register_uri_handler(httpd_handle_t, const httpd_uri_t *);
esp_err_t httpd_register_err_handler(httpd_handle_t, int, esp_err_t (*)(httpd_req_t *, httpd_err_code_t));
