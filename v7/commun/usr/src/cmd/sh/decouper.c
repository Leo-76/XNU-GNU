/* decoupe une ligne en mots et operateurs : guillemets, \, $VAR, $?, $$, jokers, commentaires */
#include "sh.h"
struct mot { char s[TLIGNE]; int n, joker, vu; };
static void ajoute(struct mot *m, char c) { if (m->n < TLIGNE - 1) m->s[m->n++] = c; m->vu = 1; }
static void ajoute_s(struct mot *m, const char *s) { while (*s) ajoute(m, *s++); }
static const char *variable(const char *p, struct mot *m)
{
    char nom[64], t[16]; int k = 0;
    if (*p == '?' || *p == '$') { snprintf(t, sizeof t, "%d", *p == '?' ? statut : getpid()); ajoute_s(m, t); return p + 1; }
    int acc = *p == '{'; if (acc) p++;
    while (k < 63 && (*p == '_' || (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9'))) nom[k++] = *p++;
    nom[k] = 0;
    if (acc && *p == '}') p++;
    if (!k) { ajoute(m, '$'); return p; }
    const char *v = getenv(nom); if (v) ajoute_s(m, v);
    return p;
}
static int fin_mot(struct mot *m, struct jeton *j, int n, int max)
{
    if (!m->vu) return n;
    m->s[m->n] = 0;
    char *liste[NMOT]; int k = 0;
    if (m->joker) k = jokers(m->s, liste, NMOT);
    if (!k) liste[0] = strdup(m->s), k = 1;
    for (int i = 0; i < k && n < max; i++) j[n].g = MOT, j[n++].s = liste[i];
    m->n = m->joker = m->vu = 0;
    return n;
}
int decouper(const char *p, struct jeton *j, int max)
{
    static struct mot m;
    int n = 0;
    m.n = m.joker = m.vu = 0;
    while (*p) {
        if (*p == ' ' || *p == '\t') { n = fin_mot(&m, j, n, max); p++; continue; }
        if (*p == '#' && !m.vu) break;
        enum genre g = MOT; int l = 1;
        if (*p == '|') g = p[1] == '|' ? (l = 2, OU) : TUBE;
        else if (*p == '&') g = p[1] == '&' ? (l = 2, ET) : FOND;
        else if (*p == ';') g = SUITE;
        else if (*p == '<') g = ENTREE;
        else if (*p == '>') g = p[1] == '>' ? (l = 2, AJOUT) : SORTIE;
        else if (*p == '2' && p[1] == '>' && !m.vu) l = 2, g = ERREURS;
        if (g != MOT) { n = fin_mot(&m, j, n, max); if (n < max) j[n].g = g, j[n++].s = NULL; p += l; continue; }
        if (*p == '\'') { m.vu = 1; for (p++; *p && *p != '\''; p++) ajoute(&m, *p); if (!*p) goto manque; p++; }
        else if (*p == '"') {
            m.vu = 1;
            for (p++; *p && *p != '"';) {
                if (*p == '\\' && p[1] && strchr("\"\\$", p[1])) ajoute(&m, p[1]), p += 2;
                else if (*p == '$') p = variable(p + 1, &m);
                else ajoute(&m, *p++);
            }
            if (!*p) goto manque;
            p++;
        }
        else if (*p == '\\' && p[1]) ajoute(&m, p[1]), p += 2;
        else if (*p == '$') p = variable(p + 1, &m);
        else { if (*p == '*' || *p == '?') m.joker = 1; ajoute(&m, *p++); }
    }
    return fin_mot(&m, j, n, max);
manque:
    dprintf(2, "sh: guillemet non ferme\n"); statut = 2;
    return 0;
}
