/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Only built with -DCM_GLIBC_COMPAT=ON, for cross builds on a host whose
 * glibc is newer than the device's. glibc 2.38 headers redirect strtol()
 * and friends to __isoc23_* symbols that older glibc lacks; these shims
 * point them back at the classic functions. */
extern long cm_strtol(const char *, char **, int) __asm__("strtol");
extern unsigned long cm_strtoul(const char *, char **, int) __asm__("strtoul");
extern long long cm_strtoll(const char *, char **, int) __asm__("strtoll");
extern unsigned long long cm_strtoull(const char *, char **, int) __asm__("strtoull");

long __isoc23_strtol(const char *s, char **e, int b) { return cm_strtol(s, e, b); }
unsigned long __isoc23_strtoul(const char *s, char **e, int b) { return cm_strtoul(s, e, b); }
long long __isoc23_strtoll(const char *s, char **e, int b) { return cm_strtoll(s, e, b); }
unsigned long long __isoc23_strtoull(const char *s, char **e, int b) { return cm_strtoull(s, e, b); }
