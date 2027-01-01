#ifndef THG_TRANSLATION_H
#define THG_TRANSLATION_H

#include <stddef.h>
#include <stdint.h>

/* Metalhawk's English translation (RHDN 490, Post Beta 2) for the loaded
 * game image. The IPS patch is supplied by the player; it never enters the
 * repository or a release. Default: Japanese (original image). */
int ThgTranslationPrepareRom(uint8_t **rom, size_t *size, const char *path);
void ThgTranslationOnMachineReady(void);

#endif
