// What the app says: packs to keep, packs to take off, what does she have, and that it is done. Nothing is kept unless it is
// signed by us, and until the very last write the toy goes on with the pack it had. How it comes here is in bluetooth.c.
//
// A message is longer than what fits through the air at once, so both sides send it in pieces. Numbers: lowest byte first.
//   the app asks      what (1), size of it all (2), where this piece begins (2), the piece
//   the toy answers   how it went (1), size of it all (2), where this piece begins (2), the piece
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PIECE_HEAD 5
#define PIECE_MOST 480        // with its head. Encrypted it still fits into one Bluetooth message (512)

enum { ASK_PACKS = 1,         // what is on her shelf: a line for each pack with topic, number and revision, then "room 22"
       ASK_TAKE = 2,          // a pack file
       ASK_REMOVE = 3,        // a topic
       ASK_FINISH = 4,        // the app has nothing more: she can be the toy again
       ASK_MORE = 5 };        // the rest of her last answer, from where it says
enum { SAYS_YES = 0,          // done. What comes with it is the answer
       SAYS_NO = 1,           // and why, in words for a parent
       SAYS_GO_ON = 2 };      // this piece is here, send the next

size_t receive(const uint8_t *piece, size_t size, uint8_t *answer);  // answer has room for PIECE_MOST. Returns its size
void receive_forget(void);       // another phone: whatever was half sent is gone
bool receive_done(void);         // the app has nothing more
bool receive_learned(void);      // at least one pack came
int64_t receive_last_us(void);   // when the phone last did something (esp_timer time)
