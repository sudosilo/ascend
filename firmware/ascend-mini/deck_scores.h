// Dick Deck high scores: a top five table per game, kept in the deck's own flash (NVS),
// so scores survive power off and stay with the deck. Each score is tagged with the
// deck's owner name from the Dick Deck catalog (the name set on the Dick Deck site),
// which is what other decks will see once multiplayer exists.
// The same file is copied into every Dick Deck game; keep the copies identical.
#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <esp_partition.h>

#define DECK_SCORES 5

struct DeckScore { uint32_t score; char tag[13]; };

struct DeckScores {
  DeckScore list[DECK_SCORES];
  int count = 0;
  char owner[13] = "PLAYER";
  Preferences *prefs = nullptr;

  void begin(Preferences &p) {
    prefs = &p;
    count = 0;
    size_t n = prefs->getBytesLength("hs");
    if (n == sizeof(list)) {
      prefs->getBytes("hs", list, sizeof(list));
      for (int i = 0; i < DECK_SCORES; i++) if (list[i].score > 0) count = i + 1;
    }
    readOwner();
  }

  // bytes 8 to 23 of the ddcat partition hold the owner name (blank means DICK on a deck)
  void readOwner() {
    const esp_partition_t *cp = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)0x40, "ddcat");
    if (!cp) return;
    uint8_t b[24];
    if (esp_partition_read(cp, 0, b, sizeof(b)) != ESP_OK || memcmp(b, "DDCAT1", 6) != 0) { strcpy(owner, "DICK"); return; }
    size_t k = 0;
    while (k < 12 && b[8 + k] >= 32 && b[8 + k] <= 126) { owner[k] = toupper(b[8 + k]); k++; }
    owner[k] = 0;
    while (k > 0 && owner[k - 1] == ' ') owner[--k] = 0;
    if (k == 0) strcpy(owner, "DICK");
  }

  uint32_t best() const { return count > 0 ? list[0].score : 0; }

  // returns the place the score landed in (0 is the top), or -1 if it did not make the table
  int add(uint32_t score) {
    if (score == 0) return -1;
    int at = count;
    for (int i = 0; i < count; i++) if (score > list[i].score) { at = i; break; }
    if (at >= DECK_SCORES) return -1;
    for (int i = min(count, DECK_SCORES - 1); i > at; i--) list[i] = list[i - 1];
    list[at].score = score;
    strncpy(list[at].tag, owner, sizeof(list[at].tag) - 1);
    list[at].tag[sizeof(list[at].tag) - 1] = 0;
    if (count < DECK_SCORES) count++;
    if (prefs) {
      DeckScore out[DECK_SCORES];
      memset(out, 0, sizeof(out));
      memcpy(out, list, sizeof(DeckScore) * count);
      prefs->putBytes("hs", out, sizeof(out));
    }
    return at;
  }
};
