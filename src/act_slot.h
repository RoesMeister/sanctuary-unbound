#ifndef ACT_SLOT_H
#define ACT_SLOT_H
/* The simulation thread steps occupied worlds in a stable order.
   Workers only receive explicit asset pointers, never this selector. */
enum { ACT_SLOTS = 5 };
extern int game_act_slot;
#endif
