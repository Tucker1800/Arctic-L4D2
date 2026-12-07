#include "trainer_state.h"
#include "source_bridge.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace state {
static Flags g;
static bool dirty = false;
static long long dirtyAt = 0;

static void FilePath(char* out, size_t n) {
    const char* lad = getenv("LOCALAPPDATA");
    if (!lad || !*lad) lad = ".";
    char dir[1024];
    snprintf(dir, sizeof dir, "%s\\Arctic\\L4D", lad);
    CreateDirectoryA(dir, nullptr);
    snprintf(out, n, "%s\\%s.arctic", dir, g.profile);
}

static void SaveNow() {
    char p[1100]; FilePath(p, sizeof p);
    FILE* f = fopen(p, "w");
    if (!f) return;
    auto& s = g;
    fprintf(f, "master=%d god=%d noclip=%d infAmmo=%d third=%d panic=%d\n",
            s.master, s.god, s.noclip, s.infAmmo, s.thirdPerson, s.panicForever);
    fprintf(f, "timescale=%.2f fov=%.1f grav=%.0f common=%d gap=%d cat=%d\n",
            s.timeScale, s.fov, s.gravity, s.commonLimit, s.specialGap, s.spawnCat);
    fprintf(f, "wm=%d acc=%.4f %.4f %.4f mem=%d\n",
            s.watermark, s.accent[0], s.accent[1], s.accent[2], s.memFeatures);
    fclose(f);
}

void LoadFromDisk() {
    char p[1100]; FilePath(p, sizeof p);
    FILE* f = fopen(p, "r");
    if (!f) return;
    char ln[256]; auto& s = g;
    while (fgets(ln, sizeof ln, f)) {
        int a,b,c,d,e,pa,wm,me,cm,gp,ct; float ts,fo,gr,ar,ag,ab;
        if (sscanf(ln, "master=%d god=%d noclip=%d infAmmo=%d third=%d panic=%d",
                   &a,&b,&c,&d,&e,&pa) == 6) {
            s.master=a; s.god=b; s.noclip=c; s.infAmmo=d; s.thirdPerson=e; s.panicForever=pa;
        } else if (sscanf(ln, "timescale=%f fov=%f grav=%f common=%d gap=%d cat=%d",
                          &ts,&fo,&gr,&cm,&gp,&ct) == 6) {
            s.timeScale=ts; s.fov=fo; s.gravity=gr; s.commonLimit=cm; s.specialGap=gp; s.spawnCat=ct;
        } else if (sscanf(ln, "wm=%d acc=%f %f %f mem=%d", &wm,&ar,&ag,&ab,&me) == 5) {
            s.watermark=wm!=0; s.accent[0]=ar; s.accent[1]=ag; s.accent[2]=ab; s.memFeatures=me!=0;
        }
    }
    fclose(f);
}

Flags& Inst() { return g; }
void Touch() { if (!dirty) { dirty = true; dirtyAt = bridge::NowMs(); } }
void TickAutosave() { if (dirty && bridge::NowMs() - dirtyAt > 600) { SaveNow(); dirty = false; } }
} // namespace state
