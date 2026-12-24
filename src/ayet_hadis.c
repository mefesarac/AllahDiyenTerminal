/*
 * ayet_hadis - Terminal acilisinda rastgele bir ayet meali ve bir hadis basar.
 *
 * Kaynaklar:
 *   Ayet  : Elmalili Hamdi Yazir meali (Tanzil.net, tr.yazir)
 *   Hadis : HadeethEnc.com (Turkce), yalnizca sahih / hasen dereceli
 *
 * Veri dosyalari (tools/veri_indir.pl ile olusturulur):
 *   ayetler.tsv  : sure \t ayet \t meal
 *   hadisler.tsv : id \t hadis \t kaynak \t derece
 *
 * Veri dizini derleme aninda DATA_DIR ile verilir; calisma aninda
 * AYET_HADIS_DATA ortam degiskeniyle degistirilebilir.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/random.h>

#ifndef DATA_DIR
#define DATA_DIR "./data"
#endif

#define MAX_WIDTH 100
#define INDENT    "  "

static const char *SURE_ADLARI[115] = {
    "",
    "Fâtiha", "Bakara", "Âl-i İmrân", "Nisâ", "Mâide", "En'âm", "A'râf",
    "Enfâl", "Tevbe", "Yûnus", "Hûd", "Yûsuf", "Ra'd", "İbrâhîm", "Hicr",
    "Nahl", "İsrâ", "Kehf", "Meryem", "Tâhâ", "Enbiyâ", "Hac", "Mü'minûn",
    "Nûr", "Furkân", "Şuarâ", "Neml", "Kasas", "Ankebût", "Rûm", "Lokmân",
    "Secde", "Ahzâb", "Sebe'", "Fâtır", "Yâsîn", "Sâffât", "Sâd", "Zümer",
    "Mü'min", "Fussilet", "Şûrâ", "Zuhruf", "Duhân", "Câsiye", "Ahkâf",
    "Muhammed", "Fetih", "Hucurât", "Kâf", "Zâriyât", "Tûr", "Necm", "Kamer",
    "Rahmân", "Vâkıa", "Hadîd", "Mücâdele", "Haşr", "Mümtehine", "Saf",
    "Cuma", "Münâfikûn", "Teğâbün", "Talâk", "Tahrîm", "Mülk", "Kalem",
    "Hâkka", "Meâric", "Nûh", "Cin", "Müzzemmil", "Müddessir", "Kıyâme",
    "İnsân", "Mürselât", "Nebe'", "Nâziât", "Abese", "Tekvîr", "İnfitâr",
    "Mutaffifîn", "İnşikâk", "Bürûc", "Târık", "A'lâ", "Gâşiye", "Fecr",
    "Beled", "Şems", "Leyl", "Duhâ", "İnşirâh", "Tîn", "Alak", "Kadr",
    "Beyyine", "Zilzâl", "Âdiyât", "Kâria", "Tekâsür", "Asr", "Hümeze",
    "Fîl", "Kureyş", "Mâûn", "Kevser", "Kâfirûn", "Nasr", "Tebbet", "İhlâs",
    "Felak", "Nâs"
};

/* ---- renkler ---- */
static int use_color;
#define C(code) (use_color ? (code) : "")
#define RESET   C("\033[0m")
#define BOLD    C("\033[1m")
#define DIM     C("\033[2m")
#define GREEN   C("\033[32m")
#define CYAN    C("\033[36m")
#define YELLOW  C("\033[33m")

/* ---- yardimcilar ---- */
static unsigned long rand_below(unsigned long n)
{
    unsigned long r;
    if (getrandom(&r, sizeof r, 0) != (ssize_t)sizeof r)
        r = (unsigned long)time(NULL) ^ ((unsigned long)getpid() << 16);
    /* modulo sapmasini onlemek icin reddetme ornekleme */
    unsigned long limit = (unsigned long)-1 - ((unsigned long)-1 % n);
    while (r >= limit) {
        if (getrandom(&r, sizeof r, 0) != (ssize_t)sizeof r)
            break;
    }
    return r % n;
}

static char *read_file(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long sz = ftell(f);
    if (sz < 0) { fclose(f); return NULL; }
    rewind(f);
    char *buf = malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t n = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[n] = '\0';
    *len = n;
    return buf;
}

/* Dosyadan rastgele bir satir secer; satiri yerinde NUL ile sonlandirir. */
static char *random_line(char *buf, size_t len)
{
    size_t count = 0;
    for (size_t i = 0; i < len; i++)
        if (buf[i] == '\n' || (i == len - 1))
            count++;
    if (count == 0)
        return NULL;

    unsigned long target = rand_below(count);
    char *p = buf;
    for (unsigned long k = 0; k < target; k++) {
        p = strchr(p, '\n');
        if (!p)
            return NULL;
        p++;
    }
    char *end = strchr(p, '\n');
    if (end)
        *end = '\0';
    return p;
}

/* TAB ile ayrilmis alanlari ayirir. */
static int split_fields(char *line, char **fields, int max)
{
    int n = 0;
    fields[n++] = line;
    for (char *p = line; *p && n < max; p++) {
        if (*p == '\t') {
            *p = '\0';
            fields[n++] = p + 1;
        }
    }
    return n;
}

/* "\n" kacislarini gercek satir sonuna cevirir. */
static void unescape(char *s)
{
    char *w = s;
    for (char *r = s; *r; r++) {
        if (r[0] == '\\' && r[1] == 'n') {
            *w++ = '\n';
            r++;
        } else {
            *w++ = *r;
        }
    }
    *w = '\0';
}

/* UTF-8 kod noktasi sayisi (ekran genisligi icin yaklasik). */
static size_t u8len(const char *s, size_t n)
{
    size_t c = 0;
    for (size_t i = 0; i < n; i++)
        if (((unsigned char)s[i] & 0xC0) != 0x80)
            c++;
    return c;
}

static int term_width(void)
{
    struct winsize ws;
    int w = 80;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0)
        w = ws.ws_col;
    if (w > MAX_WIDTH)
        w = MAX_WIDTH;
    if (w < 30)
        w = 30;
    return w;
}

/* Metni kelime sinirlarindan kaydirarak, girintili basar. */
static void print_wrapped(const char *text, int width, const char *color)
{
    int avail = width - (int)strlen(INDENT);
    const char *p = text;

    while (*p) {
        /* paragraf (satir) sonu */
        const char *pe = strchr(p, '\n');
        if (!pe)
            pe = p + strlen(p);

        size_t col = 0;
        int line_open = 0;
        const char *q = p;
        while (q < pe) {
            while (q < pe && *q == ' ')
                q++;
            if (q >= pe)
                break;
            const char *we = q;
            while (we < pe && *we != ' ')
                we++;
            size_t wl = u8len(q, (size_t)(we - q));

            if (line_open && col + 1 + wl > (size_t)avail) {
                printf("%s\n", RESET);
                line_open = 0;
                col = 0;
            }
            if (!line_open) {
                printf("%s%s", INDENT, color);
                line_open = 1;
            } else {
                putchar(' ');
                col++;
            }
            fwrite(q, 1, (size_t)(we - q), stdout);
            col += wl;
            q = we;
        }
        if (line_open)
            printf("%s\n", RESET);
        p = (*pe == '\n') ? pe + 1 : pe;
    }
}

static void print_header(const char *title, int width)
{
    printf("%s%s── %s ", BOLD, CYAN, title);
    int used = 4 + (int)u8len(title, strlen(title));
    for (int i = used; i < width; i++)
        fputs("─", stdout);
    printf("%s\n", RESET);
}

static const char *data_dir(void)
{
    const char *d = getenv("AYET_HADIS_DATA");
    return (d && *d) ? d : DATA_DIR;
}

static int show_ayet(int width)
{
    char path[4096];
    size_t len;
    snprintf(path, sizeof path, "%s/ayetler.tsv", data_dir());
    char *buf = read_file(path, &len);
    if (!buf) {
        fprintf(stderr, "ayet_hadis: %s okunamadi\n", path);
        return 1;
    }
    char *line = random_line(buf, len);
    char *f[3];
    if (!line || split_fields(line, f, 3) != 3) {
        fprintf(stderr, "ayet_hadis: %s bozuk\n", path);
        free(buf);
        return 1;
    }
    int sure = atoi(f[0]);
    int ayet = atoi(f[1]);
    unescape(f[2]);

    print_header("Âyet-i Kerîme", width);
    print_wrapped(f[2], width, GREEN);
    printf("%s%s— %s Sûresi, %d. âyet (%d:%d)%s\n", INDENT, YELLOW,
           (sure >= 1 && sure <= 114) ? SURE_ADLARI[sure] : "?",
           ayet, sure, ayet, RESET);
    printf("%s%sMeal: Elmalılı Hamdi Yazır%s\n", INDENT, DIM, RESET);
    free(buf);
    return 0;
}

static int show_hadis(int width)
{
    char path[4096];
    size_t len;
    snprintf(path, sizeof path, "%s/hadisler.tsv", data_dir());
    char *buf = read_file(path, &len);
    if (!buf) {
        fprintf(stderr, "ayet_hadis: %s okunamadi\n", path);
        return 1;
    }
    char *line = random_line(buf, len);
    char *f[4];
    if (!line || split_fields(line, f, 4) != 4) {
        fprintf(stderr, "ayet_hadis: %s bozuk\n", path);
        free(buf);
        return 1;
    }
    unescape(f[1]);
    unescape(f[2]);
    unescape(f[3]);

    print_header("Hadîs-i Şerîf", width);
    print_wrapped(f[1], width, GREEN);
    printf("%s%s— Kaynak: %s%s\n", INDENT, YELLOW, f[2], RESET);
    printf("%s%s— Derece: %s%s\n", INDENT, YELLOW, f[3], RESET);
    printf("%s%sHadeethEnc.com, hadis no. %s%s\n", INDENT, DIM, f[0], RESET);
    free(buf);
    return 0;
}

int main(int argc, char **argv)
{
    int want_ayet = 1, want_hadis = 1;

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-a") || !strcmp(argv[i], "--ayet")) {
            want_hadis = 0;
        } else if (!strcmp(argv[i], "-H") || !strcmp(argv[i], "--hadis")) {
            want_ayet = 0;
        } else if (!strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")) {
            printf("Kullanim: %s [-a|--ayet] [-H|--hadis]\n"
                   "  Rastgele bir ayet meali ve bir hadis basar.\n"
                   "  -a  yalnizca ayet,  -H  yalnizca hadis\n"
                   "  Veri dizini: %s (AYET_HADIS_DATA ile degistirilebilir)\n",
                   argv[0], data_dir());
            return 0;
        } else {
            fprintf(stderr, "ayet_hadis: bilinmeyen secenek: %s\n", argv[i]);
            return 2;
        }
    }

    use_color = isatty(STDOUT_FILENO) && !getenv("NO_COLOR");
    int width = term_width();
    int rc = 0;

    putchar('\n');
    if (want_ayet)
        rc |= show_ayet(width);
    if (want_ayet && want_hadis)
        putchar('\n');
    if (want_hadis)
        rc |= show_hadis(width);
    putchar('\n');
    return rc;
}
