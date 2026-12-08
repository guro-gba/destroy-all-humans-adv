// Headless GBA runner for automated testing.
// usage: mgba_run ROM SCRIPT OUTDIR
// SCRIPT lines:  "<frame> keys A B START ..." (keys held from that frame on)
//                "<frame> shot NAME"            (write OUTDIR/NAME.ppm)
//                "<frame> end"
#include <mgba/core/core.h>
#include <mgba/core/log.h>
#include <mgba/core/config.h>
#include <mgba/internal/gba/input.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void quiet_log(struct mLogger* l, int cat, enum mLogLevel lvl, const char* fmt, va_list args)
{
    (void) l;
    const char* name = mLogCategoryName(cat);
    int game_log = name && strstr(name, "Debug");
    if((lvl & mLOG_FATAL) || game_log) { vfprintf(stderr, fmt, args); fputc('\n', stderr); }
}

static int key_bit(const char* k)
{
    const char* names[] = { "A", "B", "SELECT", "START", "RIGHT", "LEFT", "UP", "DOWN", "R", "L" };
    for(int i = 0; i < 10; ++i) if(!strcmp(k, names[i])) return 1 << i;
    return 0;
}

int main(int argc, char** argv)
{
    if(argc < 4) { fprintf(stderr, "usage: %s ROM SCRIPT OUTDIR\n", argv[0]); return 1; }
    static struct mLogger logger = { .log = quiet_log };
    mLogSetDefaultLogger(&logger);
    struct mCore* core = mCoreFind(argv[1]);
    if(!core) { fprintf(stderr, "no core\n"); return 1; }
    core->init(core);
    mCoreInitConfig(core, NULL);
    unsigned w, h;
    core->desiredVideoDimensions(core, &w, &h);
    color_t* buf = calloc(w * h, sizeof(color_t));
    core->setVideoBuffer(core, buf, w);
    if(!mCoreLoadFile(core, argv[1])) { fprintf(stderr, "load failed\n"); return 1; }
    core->reset(core);

    FILE* sf = fopen(argv[2], "r");
    if(!sf) { fprintf(stderr, "no script\n"); return 1; }
    char line[256];
    int frame = 0, keys = 0;
    while(fgets(line, sizeof line, sf))
    {
        int at;
        char cmd[32];
        if(sscanf(line, "%d %31s", &at, cmd) != 2) continue;
        while(frame < at) { core->setKeys(core, keys); core->runFrame(core); ++frame; }
        if(!strcmp(cmd, "keys"))
        {
            keys = 0;
            char* p = strstr(line, "keys") + 4;
            char* tok = strtok(p, " \t\r\n");
            while(tok) { keys |= key_bit(tok); tok = strtok(NULL, " \t\r\n"); }
        }
        else if(!strcmp(cmd, "shot"))
        {
            char name[128], path[512];
            sscanf(line, "%*d %*s %127s", name);
            snprintf(path, sizeof path, "%s/%s.ppm", argv[3], name);
            FILE* o = fopen(path, "wb");
            fprintf(o, "P6\n%u %u\n255\n", w, h);
            for(unsigned i = 0; i < w * h; ++i)
            {
                uint32_t c = buf[i];
                unsigned char rgb[3] = { c & 0xFF, (c >> 8) & 0xFF, (c >> 16) & 0xFF };
                fwrite(rgb, 1, 3, o);
            }
            fclose(o);
        }
        else if(!strcmp(cmd, "end")) break;
    }
    core->deinit(core);
    return 0;
}
