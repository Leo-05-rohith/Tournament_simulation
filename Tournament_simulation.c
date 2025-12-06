/* tournament.c
   Features:
   - Group stage (round-robin)
   - Double elimination
   - Skill-weighted matches
   - Random scores
   - Save / Load (text file)
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_NAME 64
#define FILE_SAVE "tournament.txt"

typedef struct {
    char name[MAX_NAME];
    int skill; // 1..100
} Player;

/* ---------- Utility random helpers ---------- */
int rand_range(int a, int b) { // inclusive
    return a + rand() % (b - a + 1);
}

/* Weighted match: returns index of winner (0 => a wins, 1 => b wins) */
int weighted_winner(const Player *a, const Player *b) {
    int total = a->skill + b->skill;
    if (total <= 0) return (rand() % 2);
    int r = rand() % total;
    return (r < a->skill) ? 0 : 1;
}

/* Simulate a match and print result. Returns winner Player (copied). */
Player simulate_match(const Player *a, const Player *b) {
    int s1 = rand_range(0,5);
    int s2 = rand_range(0,5);
    int w = weighted_winner(a,b);
    // adjust scores so winner's score >= loser's score by at least 1 sometimes
    if (w == 0 && s1 <= s2) s1 = s2 + rand_range(0,2);
    if (w == 1 && s2 <= s1) s2 = s1 + rand_range(0,2);

    printf("Match: %-12s (%3d)  vs  %-12s (%3d)  =>  %s wins [%d-%d]\n",
           a->name, a->skill, b->name, b->skill, (w==0? a->name : b->name), (w==0? s1 : s2), (w==0? s2 : s1));

    return (w == 0) ? *a : *b;
}

/* ---------- Save / Load ---------- */
int save_players(const Player *players, int n, const char *fname) {
    FILE *f = fopen(fname, "w");
    if (!f) return 0;
    for (int i=0;i<n;i++) {
        fprintf(f, "%s %d\n", players[i].name, players[i].skill);
    }
    fclose(f);
    return 1;
}

int load_players(Player **out_players, int *out_n, const char *fname) {
    FILE *f = fopen(fname, "r");
    if (!f) return 0;
    Player *arr = NULL;
    int cap = 0, cnt = 0;
    char name[MAX_NAME];
    int skill;
    while (fscanf(f, "%63s %d", name, &skill) == 2) {
        if (cnt >= cap) { cap = cap? cap*2 : 8; arr = realloc(arr, cap * sizeof(Player)); }
        strncpy(arr[cnt].name, name, MAX_NAME-1);
        arr[cnt].name[MAX_NAME-1] = '\0';
        arr[cnt].skill = skill;
        cnt++;
    }
    fclose(f);
    *out_players = arr;
    *out_n = cnt;
    return 1;
}

/* ---------- Group stage (round-robin) ---------- */
/* groupsize: recommended 4. Returns malloc'd array of qualifiers (top2 per group),
   qualifier_count is set. Caller must free returned pointer. */
Player *run_group_stage(const Player *players, int n, int groupsize, int *qualifier_count) {
    if (groupsize < 2) groupsize = 2;
    int groups = (n + groupsize - 1) / groupsize; // ceil
    Player *qualifiers = NULL;
    int qcap = 0, qcnt = 0;

    printf("\n===== GROUP STAGE =====\n");
    for (int g = 0; g < groups; ++g) {
        int start = g * groupsize;
        int end = start + groupsize;
        if (end > n) end = n;
        int gsize = end - start;
        if (gsize <= 0) break;

        printf("\n-- Group %d --\n", g+1);
        for (int i = start; i < end; ++i)
            printf("Player: %-12s (skill %d)\n", players[i].name, players[i].skill);

        int *points = calloc(gsize, sizeof(int));
        // round-robin: each pair plays once
        for (int i = 0; i < gsize; ++i) {
            for (int j = i+1; j < gsize; ++j) {
                Player winner = simulate_match(&players[start+i], &players[start+j]);
                if (strcmp(winner.name, players[start+i].name) == 0) points[i] += 3;
                else points[j] += 3;
            }
        }

        // rank by points (simple selection sort)
        for (int i = 0; i < gsize; ++i) {
            for (int j = i+1; j < gsize; ++j) {
                if (points[j] > points[i]) {
                    int tmp = points[i]; points[i] = points[j]; points[j] = tmp;
                    Player tp = players[start+i]; // swap player positions in a temp array? we can't modify original
                    // Instead build a small index array
                }
            }
        }
        // Build index array to sort by points
        int *idx = malloc(gsize * sizeof(int));
        for (int i=0;i<gsize;i++) idx[i]=i;
        for (int i=0;i<gsize;i++){
            for (int j=i+1;j<gsize;j++){
                if (points[idx[j]] > points[idx[i]]) {
                    int t = idx[i]; idx[i] = idx[j]; idx[j] = t;
                }
            }
        }

        printf("\nGroup standings:\n");
        for (int k = 0; k < gsize; ++k) {
            int i = idx[k];
            printf("%d) %s - %d pts\n", k+1, players[start + i].name, points[i]);
        }

        // top two qualify (if only one in group, it qualifies)
        int take = (gsize >= 2) ? 2 : 1;
        for (int t = 0; t < take; ++t) {
            if (qcnt >= qcap) { qcap = qcap? qcap*2 : 8; qualifiers = realloc(qualifiers, qcap * sizeof(Player)); }
            qualifiers[qcnt++] = players[start + idx[t]];
        }

        free(idx);
        free(points);
    }

    *qualifier_count = qcnt;
    return qualifiers;
}

/* ---------- Double elimination ---------- */
/* players: array, m players (usually qualifiers). Returns champion (copied). */
Player run_double_elimination(Player *players, int m) {
    // We'll use dynamic arrays as queues: winners[], losers[]
    Player *winners = malloc(m * sizeof(Player));
    Player *nextWinners = malloc(m * sizeof(Player));
    Player *losers = malloc(m * sizeof(Player));
    Player *nextLosers = malloc(m * sizeof(Player));
    int wcnt = 0, lcnt = 0;

    for (int i = 0; i < m; ++i) winners[wcnt++] = players[i];

    printf("\n===== DOUBLE ELIMINATION =====\n");
    int round = 1;
    while (wcnt + lcnt > 1) {
        printf("\n--- Round %d (Winners bracket) ---\n", round);
        int nw = 0;
        // pair winners
        int i = 0;
        while (i + 1 < wcnt) {
            Player win = simulate_match(&winners[i], &winners[i+1]);
            Player lose = (strcmp(win.name, winners[i].name) == 0) ? winners[i+1] : winners[i];
            nextWinners[nw++] = win;
            // push loser to losers bracket
            losers[lcnt++] = lose;
            i += 2;
        }
        if (i < wcnt) { // bye
            printf("%s gets a bye in winners bracket\n", winners[i].name);
            nextWinners[nw++] = winners[i];
        }

        // move nextWinners to winners
        memcpy(winners, nextWinners, nw * sizeof(Player));
        wcnt = nw;

        // Now process losers bracket round
        if (lcnt > 0) {
            printf("\n--- Round %d (Losers bracket) ---\n", round);
            int nl = 0;
            i = 0;
            while (i + 1 < lcnt) {
                Player win = simulate_match(&losers[i], &losers[i+1]);
                Player lose = (strcmp(win.name, losers[i].name) == 0) ? losers[i+1] : losers[i];
                // winner stays in losers (survives), collect into nextLosers
                nextLosers[nl++] = win;
                // loser eliminated (do nothing)
                i += 2;
            }
            if (i < lcnt) { // bye in losers bracket
                printf("%s gets a bye in losers bracket\n", losers[i].name);
                nextLosers[nl++] = losers[i];
            }
            memcpy(losers, nextLosers, nl * sizeof(Player));
            lcnt = nl;
        }

        round++;
        // safety: if nothing changes, break (avoid infinite loops)
        if (wcnt + lcnt == 1) break;
    }

    // Determine finalists
    Player finalistA, finalistB;
    int fa = 0, fb = 0;
    if (wcnt > 0) { finalistA = winners[0]; fa = 1; }
    if (lcnt > 0) { finalistB = losers[0]; fb = 1; }

    // If only one left overall, that is champion
    if (!fa && fb && lcnt == 1) {
        Player champ = losers[0];
        free(winners); free(nextWinners); free(losers); free(nextLosers);
        return champ;
    }
    if (fa && !fb && wcnt == 1) {
        Player champ = winners[0];
        free(winners); free(nextWinners); free(losers); free(nextLosers);
        return champ;
    }

    // Grand final
    printf("\n=== GRAND FINAL ===\n");
    Player gf1 = finalistA;
    Player gf2 = finalistB;
    Player winner1 = simulate_match(&gf1, &gf2);

    // If winner comes from losers bracket (gf2) then bracket reset: play again
    if (strcmp(winner1.name, gf2.name) == 0) {
        printf("Bracket reset! Playing deciding match...\n");
        Player winner2 = simulate_match(&gf1, &gf2);
        free(winners); free(nextWinners); free(losers); free(nextLosers);
        return winner2;
    } else {
        free(winners); free(nextWinners); free(losers); free(nextLosers);
        return winner1;
    }
}

/* ---------- Main ---------- */
int main() {
    srand((unsigned)time(NULL));

    int n;
    printf("Enter number of players: ");
    if (scanf("%d", &n) != 1 || n <= 0) {
        printf("Invalid number.\n");
        return 1;
    }

    Player *players = malloc(n * sizeof(Player));
    printf("Enter player name and skill (1..100) each line:\n");
    for (int i=0;i<n;i++) {
        if (scanf("%63s %d", players[i].name, &players[i].skill) != 2) {
            printf("Invalid input. Example: Alice 75\n");
            free(players);
            return 1;
        }
        if (players[i].skill < 1) players[i].skill = 1;
        if (players[i].skill > 100) players[i].skill = 100;
    }

    // Save & reload to demonstrate save/load system
    if (!save_players(players, n, FILE_SAVE)) {
        printf("Warning: failed to save tournament to %s\n", FILE_SAVE);
    } else {
        printf("Tournament saved to %s\n", FILE_SAVE);
    }

    // Optionally load back (demonstration)
    Player *loaded = NULL; int loaded_n = 0;
    if (load_players(&loaded, &loaded_n, FILE_SAVE)) {
        // use loaded players
        free(players);
        players = loaded;
        n = loaded_n;
        printf("Tournament loaded from %s (%d players)\n", FILE_SAVE, n);
    } else {
        printf("Failed to load tournament file; continuing with provided players.\n");
    }

    // Group stage: groups of 4
    int qualifiers_count = 0;
    Player *qualifiers = run_group_stage(players, n, 4, &qualifiers_count);

    printf("\nQualified to Knockout (%d):\n", qualifiers_count);
    for (int i=0;i<qualifiers_count;i++) printf("%d) %s (skill %d)\n", i+1, qualifiers[i].name, qualifiers[i].skill);

    // If less than 2 qualifiers, champion is trivial
    if (qualifiers_count == 0) {
        printf("No qualifiers. Exiting.\n");
        free(players); if (qualifiers) free(qualifiers);
        return 0;
    }
    if (qualifiers_count == 1) {
        printf("\nChampion by default: %s\n", qualifiers[0].name);
        free(players); free(qualifiers);
        return 0;
    }

    Player champion = run_double_elimination(qualifiers, qualifiers_count);

    printf("\n=================================\n");
    printf("🏆 CHAMPION: %s (skill %d)\n", champion.name, champion.skill);
    printf("=================================\n");

    free(players);
    free(qualifiers);
    return 0;
}
