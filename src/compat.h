#ifndef COMPAT_H
#define COMPAT_H

#include <stdio.h>

/* Lo que cambia entre Linux (la Pi, la PC) y Windows */

int   compat_mkdir(const char *path);                   /* 0 = la creó o ya estaba */
int   compat_replace(const char *from, const char *to); /* renombra pisando el destino (0 = bien) */
int   compat_sync_file(FILE *file);
int   compat_sync_directory(const char *path);
FILE *compat_tmpfile(void);                             /* para leer y escribir, binario; se borra al cerrarlo */

/* Al arrancar: en Windows, el juego trabaja en la carpeta del .exe (data/, save/) y, si no tiene
   consola (doble clic), lo que escribe va a d2port.log, como en la Pi */
#ifdef _WIN32
int compat_ac_online(void);
void snapshot_0600(void);
#endif
void compat_start(void);
void compat_memory_kib(long *rss, long *peak, long *available);
#ifdef _WIN32
void compat_update(const char *version, int settings);
#endif

#endif
