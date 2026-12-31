#ifndef D2_HONOR_H
#define D2_HONOR_H
#include <stdio.h>
#include <string.h>

/* A difficulty unlock is not proof of a Hell clear. Read Baal's quest
   in each difficulty, including old saves without a diffmax field. */
static inline int honor_rank(const char *line)
{
    int rank=1, stage;
    if (!strncmp(line,"d1 ",3)) { rank=2; line+=3; }
    else if (!strncmp(line,"d2 ",3)) { rank=3; line+=3; }
    return !strncmp(line,"act5 ",5) &&
           sscanf(line+5,"%*d %*d %*d %*d %*d %d",&stage)==1 && stage>=4 ? rank : 0;
}
#endif
