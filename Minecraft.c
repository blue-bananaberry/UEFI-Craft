int _fltused = 0;
#include <uefi.h>

#define SCREEN_W 320
#define SCREEN_H 180
#define MAX_SKALE 12
#define WORLD_SIZE 64
#define WORLD_H 24

enum { AIR = 0, GRASS, DIRT, STONE, BRICK, WOOD, PLANKS, SAND, WATER, LEAVES };

uint32_t block_colors[] = {
    0x00000000, // AIR
    0x00388E3C, // 1: GRASS
    0x00795548, // 2: DIRT
    0x00757575, // 3: STONE
    0x00B71C1C, // 4: BRICK
    0x004E342E, // 5: WOOD
    0x00D7CCC8, // 6: PLANKS
    0x00E6CE7A, // 7: SAND
    0x001E88E5, // 8: WATER
    0x002E7D32  // 9: LEAVES
};

uint8_t world[WORLD_SIZE][WORLD_H][WORLD_SIZE];
uint32_t backbuffer[SCREEN_W * SCREEN_H];
uint32_t line_buf[SCREEN_W * MAX_SKALE];
uint32_t SKALE = 6;

float px = 32.5f, py = 16.0f, pz = 32.5f;
float vy = 0.0f;
float yaw = 0.0f, pitch = 0.0f;
int selected_block = 1;
int on_ground = 0;
uint32_t world_seed = 1337;

float f_sin(float x) {
    x -= 6.2831853f * (int)(x * 0.15915494f + (x >= 0.0f ? 0.5f : -0.5f));
    if (x > 1.5707963f) {
        x = 3.1415927f - x;
    } else if (x < -1.5707963f) {
        x = -3.1415927f - x;
    }
    float x2 = x * x;
    return x * (1.0f - x2 * (0.16666667f - x2 * 0.0083333338f));
}

float f_cos(float x) {
    return f_sin(x + 1.5707963f);
}

float hash2d(int x, int z) {
    uint32_t n = (uint32_t)(x * 374761393 + z * 668265263) ^ world_seed;
    n = (n ^ (n >> 13)) * 1274126177;
    return (float)((n ^ (n >> 16)) & 0xFFFF) / 65535.0f;
}

float smooth_noise(float x, float z) {
    int ix = (int)x, iz = (int)z;
    float fx = x - ix, fz = z - iz;
    fx = fx * fx * (3.0f - 2.0f * fx);
    fz = fz * fz * (3.0f - 2.0f * fz);
    float a = hash2d(ix, iz), b = hash2d(ix + 1, iz);
    float c = hash2d(ix, iz + 1), d = hash2d(ix + 1, iz + 1);
    return a + (b - a) * fx + (c - a) * fz + (a - b - c + d) * fx * fz;
}

void init_world() {
    int water_level = 6;
    for (int x = 0; x < WORLD_SIZE; x++) {
        for (int z = 0; z < WORLD_SIZE; z++) {
            float n = smooth_noise(x * 0.08f, z * 0.08f) * 10.0f
                    + smooth_noise(x * 0.25f, z * 0.25f) * 3.0f;
            int h = 3 + (int)n;
            if (h >= WORLD_H - 6) h = WORLD_H - 7; // оставляем место для кроны

            for (int y = 0; y < WORLD_H; y++) {
                if (y == 0) world[x][y][z] = STONE;
                else if (y < h - 2) world[x][y][z] = STONE;
                else if (y < h) world[x][y][z] = DIRT;
                else if (y == h) world[x][y][z] = (h <= water_level + 1) ? SAND : GRASS;
                else if (y <= water_level) world[x][y][z] = WATER;
                else world[x][y][z] = AIR;
            }

            if (h > water_level + 1 && x > 3 && x < WORLD_SIZE - 4 && z > 3 && z < WORLD_SIZE - 4) {
                if (hash2d(x * 3, z * 3) > 0.965f) {
                    int trunk_h = 3 + ((int)(hash2d(x, z) * 3));
                    
                    // Безопасная генерация ствола
                    for (int ty = 1; ty <= trunk_h; ty++) {
                        int wy = h + ty;
                        if (wy >= 0 && wy < WORLD_H) {
                            world[x][wy][z] = WOOD;
                        }
                    }

                    // Безопасная генерация листвы
                    for (int lx = -2; lx <= 2; lx++) {
                        for (int lz = -2; lz <= 2; lz++) {
                            for (int ly = trunk_h - 1; ly <= trunk_h + 1; ly++) {
                                int wy = h + ly;
                                if (wy >= 0 && wy < WORLD_H) {
                                    if (lx*lx + lz*lz + (ly - trunk_h)*(ly - trunk_h) <= 5) {
                                        if (world[x + lx][wy][z + lz] == AIR)
                                            world[x + lx][wy][z + lz] = LEAVES;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // Безопасный спавн игрока над поверхностью в точке (32, 32)
    px = 32.5f;
    pz = 32.5f;
    vy = 0.0f;
    py = (float)(WORLD_H - 2); // значение по умолчанию на крайний случай
    for (int y = WORLD_H - 3; y >= 0; y--) {
        if (world[32][y][32] != AIR && world[32][y][32] != WATER) {
            py = (float)(y + 1) + 0.05f;
            break;
        }
    }
}

int is_solid(float x, float y, float z) {
    int ix = (int)x, iy = (int)y, iz = (int)z;
    if (ix < 0 || ix >= WORLD_SIZE || iy < 0 || iy >= WORLD_H || iz < 0 || iz >= WORLD_SIZE) return 1;
    uint8_t b = world[ix][iy][iz];
    return (b != AIR && b != WATER);
}
int raycast(float ox, float oy, float oz, float dx, float dy, float dz, float max_dist,
            int *hx, int *hy, int *hz, int *nx, int *ny, int *nz, int *tu, int *tv) {
    int x = (int)ox, y = (int)oy, z = (int)oz;
    int stepX = (dx > 0) ? 1 : -1, stepY = (dy > 0) ? 1 : -1, stepZ = (dz > 0) ? 1 : -1;
    float tDeltaX = (dx != 0) ? (1.0f / (dx > 0 ? dx : -dx)) : 1e30f;
    float tDeltaY = (dy != 0) ? (1.0f / (dy > 0 ? dy : -dy)) : 1e30f;
    float tDeltaZ = (dz != 0) ? (1.0f / (dz > 0 ? dz : -dz)) : 1e30f;
    float tMaxX = (dx > 0) ? ((x + 1.0f - ox) * tDeltaX) : ((ox - x) * tDeltaX);
    float tMaxY = (dy > 0) ? ((y + 1.0f - oy) * tDeltaY) : ((oy - y) * tDeltaY);
    float tMaxZ = (dz > 0) ? ((z + 1.0f - oz) * tDeltaZ) : ((oz - z) * tDeltaZ);
    int last_nx = 0, last_ny = 0, last_nz = 0;
    float dist = 0;

    while (dist < max_dist) {
        if (x >= 0 && x < WORLD_SIZE && y >= 0 && y < WORLD_H && z >= 0 && z < WORLD_SIZE) {
            if (world[x][y][z] != AIR) {
                *hx = x; *hy = y; *hz = z; *nx = last_nx; *ny = last_ny; *nz = last_nz;
                float hitX = ox + dx * dist, hitY = oy + dy * dist, hitZ = oz + dz * dist;
                float u_f = 0, v_f = 0;
                if (last_nx != 0) { u_f = hitZ - (int)hitZ; v_f = 1.0f - (hitY - (int)hitY); }
                else if (last_nz != 0) { u_f = hitX - (int)hitX; v_f = 1.0f - (hitY - (int)hitY); }
                else { u_f = hitX - (int)hitX; v_f = hitZ - (int)hitZ; }
                *tu = ((int)(u_f * 16.0f)) & 15;
                *tv = ((int)(v_f * 16.0f)) & 15;
                return world[x][y][z];
            }
        }
        if (tMaxX < tMaxY) {
            if (tMaxX < tMaxZ) { dist = tMaxX; tMaxX += tDeltaX; x += stepX; last_nx = -stepX; last_ny = 0; last_nz = 0; }
            else { dist = tMaxZ; tMaxZ += tDeltaZ; z += stepZ; last_nx = 0; last_ny = 0; last_nz = -stepZ; }
        } else {
            if (tMaxY < tMaxZ) { dist = tMaxY; tMaxY += tDeltaY; y += stepY; last_nx = 0; last_ny = -stepY; last_nz = 0; }
            else { dist = tMaxZ; tMaxZ += tDeltaZ; z += stepZ; last_nx = 0; last_ny = 0; last_nz = -stepZ; }
        }
    }
    return 0;
}

uint32_t get_tex_color(int block, int nx, int ny, int nz, int u, int v) {
    uint32_t h = ((u * 73856093) ^ (v * 19349663) ^ (block * 83492791)) >> 8;
    int grain = (h & 31) - 16;
    uint32_t base = block_colors[block];

    if (block == GRASS) {
        if (ny == 1) { base = 0x0043A047; }
        else if (ny == -1) { base = 0x006D4C41; }
        else {
            int edge = 3 + ((u * 5 + (u >> 1)) % 3);
            base = (v < edge) ? 0x0043A047 : 0x00795548;
        }
    } else if (block == BRICK) {
        int row = v / 4;
        int offset = (row % 2) * 4;
        if ((v % 4 == 0) || ((u + offset) % 8 == 0)) return 0x00BDBDBD;
    } else if (block == PLANKS) {
        if (v % 4 == 0) grain -= 35;
        if ((v / 4 % 2 == 0 && u == 7) || (v / 4 % 2 == 1 && u == 15)) grain -= 30;
    } else if (block == WOOD) {
        if (ny != 0) {
            int dx = u - 8, dz = v - 8;
            base = ((dx*dx + dz*dz) % 7 < 3) ? 0x00D7CCC8 : 0x008D6E63;
        } else {
            if (u % 3 == 0) grain -= 25;
        }
    } else if (block == LEAVES) {
        if ((h & 7) == 0) return 0x001B5E20;
    } else if (block == WATER) {
        if (((u + v) % 6) == 0) grain += 20;
    }

    int r = ((base >> 16) & 0xFF) + grain;
    int g = ((base >> 8) & 0xFF) + grain;
    int b = (base & 0xFF) + grain;
    if (r < 0) r = 0; if (r > 255) r = 255;
    if (g < 0) g = 0; if (g > 255) g = 255;
    if (b < 0) b = 0; if (b > 255) b = 255;

    float mult = (ny == 1) ? 1.0f : (ny == -1) ? 0.5f : (nx != 0) ? 0.82f : 0.68f;
    return ((int)(r * mult) << 16) | ((int)(g * mult) << 8) | (int)(b * mult);
}

void render() {
    float cy = f_cos(yaw), sy = f_sin(yaw), cp = f_cos(pitch), sp = f_sin(pitch);
    float fx = sy * cp, fy = sp, fz = cy * cp;
    float rx = cy, ry = 0, rz = -sy;
    float ux = -sy * sp, uy = cp, uz = -cy * sp;

    for (int y = 0; y < SCREEN_H; y++) {
        float v = (SCREEN_H / 2.0f - y) / (SCREEN_H / 2.0f) * 0.75f;
        for (int x = 0; x < SCREEN_W; x++) {
            float u = (x - SCREEN_W / 2.0f) / (SCREEN_H / 2.0f) * 0.75f;
            float dx = fx + u * rx + v * ux;
            float dy = fy + u * ry + v * uy;
            float dz = fz + u * rz + v * uz;

            int hx, hy, hz, nx, ny, nz, tu, tv;
            int block = raycast(px, py + 1.5f, pz, dx, dy, dz, 32.0f, &hx, &hy, &hz, &nx, &ny, &nz, &tu, &tv);
            backbuffer[y * SCREEN_W + x] = block ? get_tex_color(block, nx, ny, nz, tu, tv) : 0x0087CEEB;
        }
    }

    for (int i = -3; i <= 3; i++) {
        backbuffer[(SCREEN_H / 2) * SCREEN_W + (SCREEN_W / 2 + i)] = 0x00FFFFFF;
        backbuffer[(SCREEN_H / 2 + i) * SCREEN_W + (SCREEN_W / 2)] = 0x00FFFFFF;
    }

    int slot_w = 16, start_x = (SCREEN_W - 9 * (slot_w + 3)) / 2;
    for (int i = 1; i <= 9; i++) {
        int sx = start_x + (i - 1) * (slot_w + 3);
        int sy_pos = SCREEN_H - 20;
        uint32_t border = (i == selected_block) ? 0x00FFFFFF : 0x00222222;
        for (int dy = 0; dy < slot_w; dy++) {
            for (int dx = 0; dx < slot_w; dx++) {
                int is_b = (dx < 2 || dx >= slot_w - 2 || dy < 2 || dy >= slot_w - 2);
                backbuffer[(sy_pos + dy) * SCREEN_W + (sx + dx)] = is_b ? border : get_tex_color(i, 0, 0, 1, dx, dy);
            }
        }
    }
}
int main(int argc, char **argv) {
    BS->SetWatchdogTimer(0, 0, 0, NULL);

    efi_guid_t gop_guid = EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID;
    efi_gop_t *gop = NULL;
    efi_status_t status = BS->LocateProtocol(&gop_guid, NULL, (void**)&gop);
    if (status != EFI_SUCCESS || !gop || !gop->Mode || !gop->Mode->Info) return 1;

    uint32_t mon_w = gop->Mode->Info->HorizontalResolution;
    uint32_t mon_h = gop->Mode->Info->VerticalResolution;
    uint32_t pitch_px = gop->Mode->Info->PixelsPerScanLine;
    uint32_t *fb = (uint32_t*)gop->Mode->FrameBufferBase;

    uint32_t sx = mon_w / SCREEN_W;
    uint32_t sy = mon_h / SCREEN_H;
    SKALE = (sx < sy) ? sx : sy;
    if (SKALE < 1) SKALE = 1;
    if (SKALE > MAX_SKALE) SKALE = MAX_SKALE;

    uint32_t off_x = (mon_w > SCREEN_W * SKALE) ? (mon_w - SCREEN_W * SKALE) / 2 : 0;
    uint32_t off_y = (mon_h > SCREEN_H * SKALE) ? (mon_h - SCREEN_H * SKALE) / 2 : 0;

    // Очистка всего экрана черным цветом, чтобы убрать логотип UEFI с черных полос
    for (uint32_t y = 0; y < mon_h; y++) {
        for (uint32_t x = 0; x < mon_w; x++) {
            fb[y * pitch_px + x] = 0x00000000;
        }
    }

    efi_guid_t mouse_guid = EFI_SIMPLE_POINTER_PROTOCOL_GUID;
    efi_simple_pointer_protocol_t *mouse = NULL;
    BS->LocateProtocol(&mouse_guid, NULL, (void**)&mouse);
    if (mouse) mouse->Reset(mouse, FALSE);

    int prev_lmb = 0, prev_rmb = 0;
    init_world();

    efi_input_key_t key;
    while (1) {
        while (ST->ConIn->ReadKeyStroke(ST->ConIn, &key) == EFI_SUCCESS) {
            float speed = 0.5f;
            float move_x = 0, move_z = 0;

            if (key.UnicodeChar == 'w' || key.UnicodeChar == 'W') { move_x += f_sin(yaw) * speed; move_z += f_cos(yaw) * speed; }
            if (key.UnicodeChar == 's' || key.UnicodeChar == 'S') { move_x -= f_sin(yaw) * speed; move_z -= f_cos(yaw) * speed; }
            if (key.UnicodeChar == 'a' || key.UnicodeChar == 'A') { move_x -= f_cos(yaw) * speed; move_z += f_sin(yaw) * speed; }
            if (key.UnicodeChar == 'd' || key.UnicodeChar == 'D') { move_x += f_cos(yaw) * speed; move_z -= f_sin(yaw) * speed; }

            if (!is_solid(px + move_x, py + 0.1f, pz) && !is_solid(px + move_x, py + 1.5f, pz)) px += move_x;
            if (!is_solid(px, py + 0.1f, pz + move_z) && !is_solid(px, py + 1.5f, pz + move_z)) pz += move_z;

            if (key.UnicodeChar == ' ' && on_ground) { vy = 0.45f; on_ground = 0; }
            if (key.UnicodeChar >= '1' && key.UnicodeChar <= '9') selected_block = key.UnicodeChar - '0';
            
            if (key.UnicodeChar == 'r' || key.UnicodeChar == 'R') {
                world_seed += 9973;
                init_world();
            }
            if (key.ScanCode == SCAN_ESC) return 0;
        }

        if (mouse) {
            efi_simple_pointer_state_t m_state;
            if (mouse->GetState(mouse, &m_state) == EFI_SUCCESS) {
                float res_x = (mouse->Mode->ResolutionX > 0) ? (float)mouse->Mode->ResolutionX : 1.0f;
                float res_y = (mouse->Mode->ResolutionY > 0) ? (float)mouse->Mode->ResolutionY : 1.0f;
                yaw   += ((float)m_state.RelativeMovementX / res_x) * 0.05f;
                pitch -= ((float)m_state.RelativeMovementY / res_y) * 0.05f;

                if (pitch > 1.2f) pitch = 1.2f;
                if (pitch < -1.2f) pitch = -1.2f;

                int lmb_click = m_state.LeftButton && !prev_lmb;
                int rmb_click = m_state.RightButton && !prev_rmb;
                prev_lmb = m_state.LeftButton;
                prev_rmb = m_state.RightButton;

                if (lmb_click || rmb_click) {
                    int hx, hy, hz, nx, ny, nz, tu, tv;
                    float fx = f_sin(yaw) * f_cos(pitch), fy = f_sin(pitch), fz = f_cos(yaw) * f_cos(pitch);
                    if (raycast(px, py + 1.5f, pz, fx, fy, fz, 7.0f, &hx, &hy, &hz, &nx, &ny, &nz, &tu, &tv)) {
                        if (lmb_click && hy > 0) {
                            world[hx][hy][hz] = AIR;
                        } else if (rmb_click) {
                            int bx = hx + nx, by = hy + ny, bz = hz + nz;
                            if (bx >= 0 && bx < WORLD_SIZE && by >= 0 && by < WORLD_H && bz >= 0 && bz < WORLD_SIZE) {
                                // Не даем поставить блок внутрь ног или головы игрока
                                int p_bx = (int)px, p_bz = (int)pz;
                                int p_by1 = (int)(py + 0.1f), p_by2 = (int)(py + 1.5f);
                                if (!(bx == p_bx && bz == p_bz && (by == p_by1 || by == p_by2))) {
                                    world[bx][by][bz] = selected_block;
                                }
                            }
                        }
                    }
                }
            }
        }

        vy -= 0.05f;
        if (vy < -0.5f) vy = -0.5f;
        if (!is_solid(px, py + vy, pz) && !is_solid(px, py + vy + 1.6f, pz)) {
            py += vy;
            on_ground = 0;
        } else {
            if (vy < 0) on_ground = 1;
            vy = 0;
        }

        render();

        uint32_t out_w = (SCREEN_W * SKALE < mon_w) ? (SCREEN_W * SKALE) : mon_w;
        for (uint32_t y = 0; y < SCREEN_H; y++) {
            for (uint32_t x = 0; x < SCREEN_W; x++) {
                uint32_t c = backbuffer[y * SCREEN_W + x];
                for (uint32_t dx = 0; dx < SKALE; dx++) line_buf[x * SKALE + dx] = c;
            }
            for (uint32_t dy = 0; dy < SKALE; dy++) {
                uint32_t py_out = off_y + y * SKALE + dy;
                if (py_out >= mon_h) break;
                uint32_t *dst32 = fb + py_out * pitch_px + off_x;
                uint64_t *dst64 = (uint64_t*)dst32;
                uint64_t *src64 = (uint64_t*)line_buf;
                for (uint32_t i = 0; i < out_w / 2; i++) dst64[i] = src64[i];
                if (out_w & 1) dst32[out_w - 1] = line_buf[out_w - 1];
            }
        }
        BS->Stall(16000);
    }
    return 0;
}
