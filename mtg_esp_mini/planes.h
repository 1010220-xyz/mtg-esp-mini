/* The 86 Planechase Anthology cards (data in planes.c, copied from
   MTG-ESP / knobby). */
#ifndef MINI_PLANES_H
#define MINI_PLANES_H

#define PLANE_CARD_COUNT 86

typedef struct {
    const char *name;
    const char *type;
    unsigned char phenomenon;   /* 1 = phenomenon (no chaos ability) */
    const char *text;
    const char *chaos;
} plane_card_t;

#ifdef __cplusplus
extern "C" {
#endif
extern const plane_card_t plane_cards[PLANE_CARD_COUNT];
#ifdef __cplusplus
}
#endif

#endif
