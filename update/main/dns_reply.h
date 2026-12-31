#pragma once
#include <stddef.h>
#include <stdint.h>

#define DNS_MOST 512   // the longest plain DNS message there is

// Answers any "where is this website?" with the toy's own address, so the phone opens the toy's page by itself.
// The question comes from outside, so every byte of it is checked. ip is in network byte order.
// Returns the length of the answer, or 0 when the question must be ignored.
size_t dns_reply(const uint8_t *ask, size_t ask_len, uint32_t ip, uint8_t *out, size_t out_len);
