#include <pthread.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <android/log.h>
#include "And64InlineHook.hpp"

// ===== Datos del dump.cs (validos SOLO para esta version) =====
#define RVA_PLAYER_ONENABLE   0x1F491AC
#define RVA_ENTITY_UPDATE     0x1F468F0
#define RVA_POWER_UPDATE      0x200150C

#define OFF_PLAYER_ENTITY     0x28
#define OFF_ENTITY_WALLHACK   0x81
#define OFF_ENTITY_WALLMASK   0x84
#define OFF_POWER_LEVELS      0x30
#define OFF_LEVEL_COOLDOWN    0x10

volatile bool g_noclip = true;
volatile bool g_noCooldown = true;
void* g_player = nullptr;

// ===== Registro en archivo =====
static void logmsg(const char* fmt, ...) {
    char msg[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    __android_log_print(ANDROID_LOG_INFO, "SDDMOD", "%s", msg);

    char pkg[256] = {0};
    FILE* c = fopen("/proc/self/cmdline", "r");
    if (c) { size_t n = fread(pkg, 1, sizeof(pkg) - 1, c); (void)n; fclose(c); }
    if (pkg[0] == 0) strcpy(pkg, "unknown");

    char dir[600], path[700];
    snprintf(dir, sizeof(dir), "/storage/emulated/0/Android/media/%s", pkg);
    mkdir(dir, 0777);
    snprintf(path, sizeof(path), "%s/mod_log.txt", dir);
    FILE* f = fopen(path, "a");
    if (f) { fprintf(f, "%s\n", msg); fclose(f); }
}

static bool seen_player = false, seen_entity = false, seen_cmp = false, seen_me = false, seen_power = false;

// ----- Jugador -----
void (*old_PlayerOnEnable)(void*);
void new_PlayerOnEnable(void* self) {
    g_player = self;
    if (!seen_player) { seen_player = true; logmsg("HOOK OK: MalakEntityPlayer.OnEnable se ejecuto, player=%p", self); }
    old_PlayerOnEnable(self);
}

// ----- Entidad: atravesar paredes -----
void (*old_EntityUpdate)(void*);
void new_EntityUpdate(void* self) {
    if (!seen_entity) { seen_entity = true; logmsg("HOOK OK: MalakEntity.Update se ejecuto, g_player=%p", g_player); }
    if (g_noclip && g_player) {
        void* myEntity = *(void**)((uintptr_t)g_player + OFF_PLAYER_ENTITY);
        if (!seen_cmp) { seen_cmp = true; logmsg("comparando: entityTarget=%p self=%p", myEntity, self); }
        if (self && self == myEntity) {
            if (!seen_me) {
                seen_me = true;
                logmsg("JUGADOR reconocido. wallHack antes=%d", (int)*(bool*)((uintptr_t)self + OFF_ENTITY_WALLHACK));
            }
            *(bool*)((uintptr_t)self + OFF_ENTITY_WALLHACK) = true;
            *(int*)((uintptr_t)self + OFF_ENTITY_WALLMASK) = 0;
        }
    }
    old_EntityUpdate(self);
}

// ----- Poderes: cooldown a 0 -----
void (*old_PowerUpdate)(void*);
void new_PowerUpdate(void* self) {
    if (self) {
        void* levels = *(void**)((uintptr_t)self + OFF_POWER_LEVELS);
        if (levels) {
            int n = *(int*)((uintptr_t)levels + 0x18);
            if (n < 0 || n > 16) n = 0;
            if (!seen_power) {
                seen_power = true;
                float cd0 = -1.0f;
                if (n > 0) {
                    void* lv0 = *(void**)((uintptr_t)levels + 0x20);
                    if (lv0) cd0 = *(float*)((uintptr_t)lv0 + OFF_LEVEL_COOLDOWN);
                }
                logmsg("HOOK OK: MalakPowerBase.Update se ejecuto. niveles=%d cooldown_nivel0=%f", n, cd0);
            }
            if (g_noCooldown) {
                for (int i = 0; i < n; i++) {
                    void* lv = *(void**)((uintptr_t)levels + 0x20 + 8 * i);
                    if (lv) *(float*)((uintptr_t)lv + OFF_LEVEL_COOLDOWN) = 0.0f;
                }
            }
        }
    }
    old_PowerUpdate(self);
}

uintptr_t find_base() {
    FILE* f = fopen("/proc/self/maps", "r");
    char line[512];
    uintptr_t base = 0;
    while (f && fgets(line, sizeof(line), f)) {
        if (strstr(line, "libil2cpp.so")) {
            base = strtoull(line, nullptr, 16);
            break;
        }
    }
    if (f) fclose(f);
    return base;
}

void* mod_thread(void*) {
    logmsg("mod_thread iniciado, esperando libil2cpp.so");
    uintptr_t base = 0;
    while (!(base = find_base())) usleep(500000);
    logmsg("libil2cpp.so encontrada, base=0x%lx", (unsigned long)base);
    sleep(8);

    A64HookFunction((void*)(base + RVA_PLAYER_ONENABLE), (void*)new_PlayerOnEnable, (void**)&old_PlayerOnEnable);
    A64HookFunction((void*)(base + RVA_ENTITY_UPDATE),   (void*)new_EntityUpdate,   (void**)&old_EntityUpdate);
    A64HookFunction((void*)(base + RVA_POWER_UPDATE),    (void*)new_PowerUpdate,    (void**)&old_PowerUpdate);
    logmsg("3 hooks instalados");
    return nullptr;
}

__attribute__((constructor))
void init() {
    logmsg("libmod.so CARGADA");
    pthread_t t;
    pthread_create(&t, nullptr, mod_thread, nullptr);
}
