#include <pthread.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "dobby.h"

// ===== Datos sacados de tu dump.cs (validos SOLO para esta version del juego) =====
#define RVA_PLAYER_ONENABLE   0x1F491AC   // MalakEntityPlayer.OnEnable
#define RVA_ENTITY_UPDATE     0x1F468F0   // MalakEntity.Update
#define RVA_POWER_UPDATE      0x200150C   // MalakPowerBase.Update

#define OFF_PLAYER_ENTITY     0x28        // MalakEntityPlayer.entityTarget
#define OFF_ENTITY_WALLHACK   0x81        // MalakEntity.wallHack (bool)
#define OFF_POWER_LEVELS      0x30        // MalakPowerBase.m_powerLevels
#define OFF_LEVEL_COOLDOWN    0x10        // powerLevels.cooldown (float)

// ===== Interruptores (luego los controla el menu) =====
volatile bool g_noclip = true;
volatile bool g_noCooldown = true;

void* g_player = nullptr;

// ----- Jugador: guardamos su puntero al activarse -----
void (*old_PlayerOnEnable)(void*);
void new_PlayerOnEnable(void* self) {
    g_player = self;
    old_PlayerOnEnable(self);
}

// ----- Entidad: atravesar paredes solo para el jugador -----
void (*old_EntityUpdate)(void*);
void new_EntityUpdate(void* self) {
    if (g_noclip && g_player) {
        void* myEntity = *(void**)((uintptr_t)g_player + OFF_PLAYER_ENTITY);
        if (self && self == myEntity)
            *(bool*)((uintptr_t)self + OFF_ENTITY_WALLHACK) = true;
    }
    old_EntityUpdate(self);
}

// ----- Poderes: cooldown a 0 en todos los niveles -----
void (*old_PowerUpdate)(void*);
void new_PowerUpdate(void* self) {
    if (g_noCooldown && self) {
        void* levels = *(void**)((uintptr_t)self + OFF_POWER_LEVELS);
        if (levels) {
            int n = *(int*)((uintptr_t)levels + 0x18);
            for (int i = 0; i < n && i < 16; i++) {
                void* lv = *(void**)((uintptr_t)levels + 0x20 + 8 * i);
                if (lv) *(float*)((uintptr_t)lv + OFF_LEVEL_COOLDOWN) = 0.0f;
            }
        }
    }
    old_PowerUpdate(self);
}

// ----- Buscar donde esta cargada libil2cpp.so -----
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
    uintptr_t base = 0;
    while (!(base = find_base())) usleep(500000);
    sleep(8);

    DobbyHook((void*)(base + RVA_PLAYER_ONENABLE), (void*)new_PlayerOnEnable, (void**)&old_PlayerOnEnable);
    DobbyHook((void*)(base + RVA_ENTITY_UPDATE),   (void*)new_EntityUpdate,   (void**)&old_EntityUpdate);
    DobbyHook((void*)(base + RVA_POWER_UPDATE),    (void*)new_PowerUpdate,    (void**)&old_PowerUpdate);
    return nullptr;
}

__attribute__((constructor))
void init() {
    pthread_t t;
    pthread_create(&t, nullptr, mod_thread, nullptr);
}
