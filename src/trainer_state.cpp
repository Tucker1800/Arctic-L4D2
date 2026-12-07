#include "trainer_state.h"
#include "source_bridge.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace state {
static Flags g;
static bool  dirty = false;
static long long dirtyAt = 0;

static void FilePath(char* out, size_t n) {
    const char* lad = getenv("LOCALAPPDATA");
    if (!lad || !*lad) lad = ".";
    char dir[1024];
    snprintf(dir, sizeof dir, "%s\\Arctic\\L4D", lad);
    CreateDirectoryA(dir, nullptr);                     // ok if exists
    snprintf(out, n, "%s\\%s.arctic", dir, g.profile);
}

static void SaveNow() {
    char p[1100]; FilePath(p, sizeof p);
    FILE* f = fopen(p, "w");
    if (!f) return;
    auto& s = g;
    fprintf(f, "master=%d god=%d noclip=%d infAmmo=%d third=%d\n",
            s.master, s.god, s.noclip, s.infAmmo, s.thirdPerson);
    fprintf(f, "timescale=%.2f wm=%d acc=%.4f %.4f %.4f\n",
            s.timeScale, s.watermark, s.accent[0], s.accent[1], s.accent[2]);
    fclose(f);
}

void LoadFromDisk() {
    char p[1100]; FilePath(p, sizeof p);
    FILE* f = fopen(p, "r");
    if (!f) return;
    char ln[256]; auto& s = g;
    while (fgets(ln, sizeof ln, f)) {
        int a,b,c,d,e; float ts,ar,ag,ab; int wm;
        if (sscanf(ln, "master=%d god=%d noclip=%d infAmmo=%d third=%d",
                   &a,&b,&c,&d,&e) == 5) {
            s.master=a; s.god=b; s.noclip=c; s.infAmmo=d; s.thirdPerson=e;
        } else if (sscanf(ln, "timescale=%f wm=%d acc=%f %f %f",
                          &ts,&wm,&ar,&ag,&ab) == 5) {
            s.timeScale=ts; s.watermark=wm!=0;
            s.accent[0]=ar; s.accent[1]=ag; s.accent[2]=ab;
        }
    }
    fclose(f);
}

Flags& Inst() { return g; }
void Touch() { if (!dirty) { dirty = true; dirtyAt = bridge::NowMs(); } }
void TickAutosave() { if (dirty && bridge::NowMs() - dirtyAt > 600) { SaveNow(); dirty = false; } }
} // namespace state
