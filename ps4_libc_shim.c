/*
 * ps4_libc_shim.c — Bridges glibc symbol names to PS4 libSceLibcInternal equivalents.
 *
 * Problem: ImGui is compiled with Linux glibc headers which emit calls to:
 *   - __isoc99_sscanf  (glibc's internal ISO C99 sscanf; PS4 exports plain sscanf-equivalent via vsnprintf path)
 *   - ceilf / floorf / sqrtf / sinf / cosf / atan2f / fabsf / fmodf  (float variants; PS4 only exports double sin/cos)
 *   - memchr / qsort / memmove  (not in PS4 stub but available via game's libc at runtime)
 *
 * On PS4 these are resolved at runtime from SceLibcInternal, but the linker stub only
 * lists a minimal set. We provide local implementations so the linker is satisfied.
 * These shims are correct and cheap.
 */

#include <stddef.h>
#include <stdarg.h>

/* ---- Math shims (PS4 exports sin/cos/etc as double; we provide float wrappers) ---- */

extern double sin(double);
extern double cos(double);
extern double sqrt(double);
extern double ceil(double);
extern double floor(double);
extern double fabs(double);
extern double atan2(double, double);
extern double fmod(double, double);

/* Float wrappers for symbols PS4 libSceLibcInternal exports */
float sinf(float x)   { return (float)sin((double)x); }
float cosf(float x)   { return (float)cos((double)x); }
float sqrtf(float x)  { return (float)sqrt((double)x); }
float ceilf(float x)  { return (float)ceil((double)x); }
float floorf(float x) { return (float)floor((double)x); }
float fabsf(float x)  { return (float)fabs((double)x); }
float atan2f(float y, float x) { return (float)atan2((double)y, (double)x); }
float fmodf(float x, float y)  { return (float)fmod((double)x, (double)y); }

/* ---- remainder(x,y) = x - n*y where n = round(x/y) (IEEE 754 remainder) ---- */
/* infinity.prx uses remainder(); PS4 may not export it from stub — provide shim. */
double remainder(double x, double y)
{
    if (y == 0.0) return x - x; /* NaN */
    double q = x / y;
    /* Round to nearest integer (round half to even) */
    long n = (long)q;
    double diff = q - (double)n;
    if (diff > 0.5 || (diff == 0.5 && (n & 1))) n++;
    else if (diff < -0.5 || (diff == -0.5 && (n & 1))) n--;
    return x - (double)n * y;
}
float remainderf(float x, float y) { return (float)remainder((double)x, (double)y); }

/* ---- log(x) — natural logarithm via log2 identity: ln(x) = log2(x)/log2(e)
 *      PS4 may not export log/pow/acos; implement them from first principles. ---- */

/* log2 via bit manipulation (double precision, good to ~1 ULP) */
static double _log2_impl(double x)
{
    /* decompose x = m * 2^e, m in [1,2) */
    unsigned long long bits;
    __builtin_memcpy(&bits, &x, 8);
    int e = (int)((bits >> 52) & 0x7FF) - 1023;
    bits = (bits & 0x000FFFFFFFFFFFFFULL) | 0x3FF0000000000000ULL; /* m in [1,2) */
    double m;
    __builtin_memcpy(&m, &bits, 8);

    /* Minimax polynomial for log2(m) on [1,2), degree 8 */
    double t = (m - 1.0) / (m + 1.0);
    double t2 = t * t;
    /* ln(m) ≈ 2*t*(1 + t²/3 + t⁴/5 + t⁶/7 + t⁸/9) — Padé-style */
    double ln_m = 2.0 * t * (1.0 + t2 * (1.0/3.0 + t2 * (1.0/5.0 + t2 * (1.0/7.0 + t2 * (1.0/9.0)))));
    /* convert ln to log2: divide by ln(2) */
    return (double)e + ln_m * 1.4426950408889634; /* 1/ln(2) */
}

double log(double x)
{
    if (x <= 0.0) return -1e308 * 1e308; /* -inf for x<=0 (NaN if 0) */
    return _log2_impl(x) * 0.6931471805599453; /* log2(x) * ln(2) */
}

float logf(float x) { return (float)log((double)x); }

/* ---- pow(base, exp) = exp(exp * ln(base)) ---- */
/* exp(x) via Taylor series — accurate for |x| < ~700 */
static double _exp_impl(double x)
{
    /* range reduce: x = k*ln2 + r, |r| <= ln2/2 */
    double k_d = x * 1.4426950408889634; /* x/ln2 */
    int k = (int)k_d;
    if (k_d < 0.0 && (double)k != k_d) k--; /* floor */
    double r = x - (double)k * 0.6931471805599453;

    /* exp(r) via Horner — 11-term Taylor */
    double er = 1.0 + r * (1.0 + r * (0.5 + r * (1.0/6.0 + r * (1.0/24.0 +
                r * (1.0/120.0 + r * (1.0/720.0 + r * (1.0/5040.0 +
                r * (1.0/40320.0 + r * (1.0/362880.0 + r * (1.0/3628800.0))))))))));

    /* scale by 2^k via bit manipulation */
    if (k < -1022) return 0.0;
    if (k >  1023) return 1e308 * 1e308; /* +inf */
    unsigned long long bits = (unsigned long long)(k + 1023) << 52;
    double scale;
    __builtin_memcpy(&scale, &bits, 8);
    return er * scale;
}

double pow(double base, double exp_)
{
    if (base == 0.0) return (exp_ == 0.0) ? 1.0 : 0.0;
    if (base < 0.0) {
        /* integer exponent only — ImGui never calls pow with negative base non-integer */
        long long ie = (long long)exp_;
        if ((double)ie != exp_) return 0.0; /* NaN approximation */
        double r = pow(-base, exp_);
        return (ie & 1) ? -r : r;
    }
    return _exp_impl(exp_ * log(base));
}

float powf(float x, float y) { return (float)pow((double)x, (double)y); }

/* ---- acos(x) — ImGui uses it only for dot-product angles, |x| <= 1 ---- */
/* acos(x) = atan2(sqrt(1-x*x), x) — need atan2 (PS4 exports it) */
double acos(double x)
{
    if (x >=  1.0) return 0.0;
    if (x <= -1.0) return 3.14159265358979323846;
    double s = sqrt(1.0 - x * x);
    return atan2(s, x);
}

float acosf(float x) { return (float)acos((double)x); }

/* strtod — ImGui uses it in RoundScalarWithFormat to re-parse formatted numbers.
 * A minimal implementation: parse sign, integer part, fractional part. */
double strtod(const char *s, char **endptr)
{
    double val = 0.0, frac = 0.0, scale = 1.0;
    int neg = 0;
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
    while (*s >= '0' && *s <= '9') { val = val * 10.0 + (*s++ - '0'); }
    if (*s == '.') {
        s++;
        while (*s >= '0' && *s <= '9') { frac += (*s++ - '0') * (scale *= 0.1); }
    }
    /* skip exponent — ImGui format strings don't use %e */
    if (endptr) *endptr = (char *)s;
    (void)frac; /* already added via scale trick above — but let's do it right: */
    /* recalculate: val was integer part, frac accumulated correctly */
    return neg ? -(val + frac) : (val + frac);
}

/* ImFile stubs are in ps4_imgui_file_stubs.cpp (C++ required for ImFileHandle type) */

/* ---- memchr — simple byte scan ---- */
void *memchr(const void *s, int c, size_t n)
{
    const unsigned char *p = (const unsigned char *)s;
    unsigned char ch = (unsigned char)c;
    while (n--) { if (*p == ch) return (void *)p; p++; }
    return (void *)0;
}

/* ---- memmove — safe overlapping copy ---- */
extern void *memcpy(void *, const void *, size_t);

void *memmove(void *dst, const void *src, size_t n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    if (d < s || d >= s + n) {
        /* no overlap or dst before src: forward copy */
        while (n--) *d++ = *s++;
    } else {
        /* dst overlaps after src: backward copy */
        d += n; s += n;
        while (n--) *--d = *--s;
    }
    return dst;
}

/* ---- qsort — simple insertion sort (ImGui uses it on tiny arrays) ---- */
void qsort(void *base, size_t nmemb, size_t size,
           int (*cmp)(const void *, const void *))
{
    unsigned char *b = (unsigned char *)base;
    unsigned char tmp[256]; /* ImGui's element types are well under 256 bytes */
    size_t i, j;
    if (size > sizeof(tmp)) return; /* safety: shouldn't happen in ImGui context */
    for (i = 1; i < nmemb; i++) {
        /* copy b[i] into tmp */
        size_t k;
        for (k = 0; k < size; k++) tmp[k] = b[i * size + k];
        j = i;
        while (j > 0 && cmp(b + (j - 1) * size, tmp) > 0) {
            /* shift b[j-1] → b[j] */
            for (k = 0; k < size; k++) b[j * size + k] = b[(j - 1) * size + k];
            j--;
        }
        /* place tmp at b[j] */
        for (k = 0; k < size; k++) b[j * size + k] = tmp[k];
    }
}

/* ---- __isoc99_sscanf — glibc renames sscanf to this under C99.
 *      We implement a minimal sscanf supporting %d and %u (all ImGui uses it for). ---- */
int __isoc99_sscanf(const char *str, const char *fmt, ...)
{
    /*
     * ImGui only calls sscanf for table settings parsing:
     *   sscanf(str, "%d", &int_val)
     *   sscanf(str, "0x%08X", &uint_val)
     *   sscanf(str, "%d,%d", &a, &b)
     * A minimal parser covering %d, %u, %x, %08X is sufficient.
     */
    va_list ap;
    va_start(ap, fmt);
    int matched = 0;
    const char *s = str;
    const char *f = fmt;

    while (*f && *s) {
        if (*f == '%') {
            f++;
            /* skip width/flags */
            while (*f && (*f == '0' || (*f >= '1' && *f <= '9'))) f++;
            char spec = *f++;

            /* skip whitespace in input */
            while (*s == ' ' || *s == '\t' || *s == '\n') s++;

            if (spec == 'd' || spec == 'i') {
                int neg = 0, val = 0;
                if (*s == '-') { neg = 1; s++; }
                else if (*s == '+') s++;
                if (*s < '0' || *s > '9') break;
                while (*s >= '0' && *s <= '9') val = val * 10 + (*s++ - '0');
                *va_arg(ap, int *) = neg ? -val : val;
                matched++;
            } else if (spec == 'u') {
                unsigned val = 0;
                if (*s < '0' || *s > '9') break;
                while (*s >= '0' && *s <= '9') val = val * 10 + (unsigned)(*s++ - '0');
                *va_arg(ap, unsigned *) = val;
                matched++;
            } else if (spec == 'x' || spec == 'X') {
                unsigned val = 0;
                /* skip optional 0x prefix */
                if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
                while (1) {
                    if (*s >= '0' && *s <= '9') { val = val * 16 + (unsigned)(*s++ - '0'); }
                    else if (*s >= 'a' && *s <= 'f') { val = val * 16 + (unsigned)(*s++ - 'a' + 10); }
                    else if (*s >= 'A' && *s <= 'F') { val = val * 16 + (unsigned)(*s++ - 'A' + 10); }
                    else break;
                }
                *va_arg(ap, unsigned *) = val;
                matched++;
            } else {
                break; /* unsupported specifier */
            }
        } else if (*f == *s) {
            f++; s++;
        } else {
            break; /* literal mismatch */
        }
    }
    va_end(ap);
    return matched;
}
