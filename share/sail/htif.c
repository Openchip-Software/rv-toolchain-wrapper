/*
 * Minimal C runtime for running programs in the Sail model: console
 * output and exit through HTIF, and a few libc functions that small test
 * programs and the compiler use (printf, puts, putchar, memset, memcpy).
 *
 * printf supports %d %i %u %x %X %c %s %p %%, the flags '-' and '0', a
 * field width and the length modifiers l, ll and z.
 */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

volatile uint64_t tohost __attribute__((section(".tohost"), aligned(64)));
volatile uint64_t fromhost __attribute__((section(".tohost"), aligned(64)));

static void htif(uint64_t dev, uint64_t cmd, uint64_t payload)
{
  tohost = (dev << 56) | (cmd << 48) | payload;
  while (tohost != 0)                  /* the simulator clears tohost */
    ;
}

int putchar(int c)
{
  htif(1, 1, (unsigned char)c);
  return (unsigned char)c;
}

__attribute__((noreturn)) void exit(int status)
{
  for (;;)
    tohost = ((uint64_t)(unsigned)status << 1) | 1;
}

static void put_str(const char *s)
{
  while (*s)
    putchar(*s++);
}

int puts(const char *s)
{
  put_str(s);
  putchar('\n');
  return 0;
}

__attribute__((noreturn)) void __trap(uint64_t mcause, uint64_t mepc,
                                      uint64_t mtval)
{
  static const char hex[] = "0123456789abcdef";
  const uint64_t v[3] = { mcause, mepc, mtval };
  const char *name[3] = { "trap: mcause=0x", " mepc=0x", " mtval=0x" };
  for (int i = 0; i < 3; ++i) {
    put_str(name[i]);
    for (int s = 60; s >= 0; s -= 4)
      putchar(hex[(v[i] >> s) & 15]);
  }
  putchar('\n');
  exit(3);
}

void *memset(void *d, int c, size_t n)
{
  unsigned char *p = d;
  while (n--)
    *p++ = (unsigned char)c;
  return d;
}

void *memcpy(void *d, const void *s, size_t n)
{
  unsigned char *p = d;
  const unsigned char *q = s;
  while (n--)
    *p++ = *q++;
  return d;
}

static void put_num(uint64_t u, int neg, unsigned base, int upper,
                    int width, int zero, int left)
{
  const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
  char buf[24];
  int n = 0;
  do {
    buf[n++] = digits[u % base];
    u /= base;
  } while (u);
  int len = n + neg;
  if (neg && zero)
    putchar('-');
  if (!left)
    for (; len < width; ++len)
      putchar(zero ? '0' : ' ');
  if (neg && !zero)
    putchar('-');
  while (n)
    putchar(buf[--n]);
  for (; len < width; ++len)
    putchar(' ');
}

int printf(const char *fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  for (; *fmt; ++fmt) {
    if (*fmt != '%') {
      putchar(*fmt);
      continue;
    }
    int left = 0, zero = 0, width = 0, lng = 0;
    for (;; ++fmt) {
      if (fmt[1] == '-')      left = 1;
      else if (fmt[1] == '0') zero = 1;
      else break;
    }
    while (fmt[1] >= '0' && fmt[1] <= '9')
      width = width * 10 + (*++fmt - '0');
    while (fmt[1] == 'l' || fmt[1] == 'z') {
      ++fmt;
      ++lng;
    }
    if (left)
      zero = 0;
    switch (*++fmt) {
    case 'd':
    case 'i': {
      int64_t v = lng ? va_arg(ap, int64_t) : va_arg(ap, int);
      put_num(v < 0 ? -(uint64_t)v : (uint64_t)v, v < 0, 10, 0, width, zero, left);
      break;
    }
    case 'u':
    case 'x':
    case 'X': {
      uint64_t v = lng ? va_arg(ap, uint64_t) : va_arg(ap, unsigned);
      put_num(v, 0, *fmt == 'u' ? 10 : 16, *fmt == 'X', width, zero, left);
      break;
    }
    case 'p':
      put_str("0x");
      put_num((uintptr_t)va_arg(ap, void *), 0, 16, 0, width, zero, left);
      break;
    case 'c':
      putchar(va_arg(ap, int));
      break;
    case 's':
      put_str(va_arg(ap, const char *));
      break;
    case '%':
      putchar('%');
      break;
    case '\0':
      --fmt;
      break;
    default:
      putchar('%');
      putchar(*fmt);
    }
  }
  va_end(ap);
  return 0;
}
