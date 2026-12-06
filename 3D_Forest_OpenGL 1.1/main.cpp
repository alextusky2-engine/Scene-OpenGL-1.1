// ============================================================
//  Ћес дл€ Windows XP  (OpenGL 1.1, чистый WinAPI, без шейдеров)
//  ”правление: W A S D - ходьба, мышь - обзор,
//              Shift - бег, Esc - выход
// ============================================================
#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "glu32.lib")

// ===================== Ќј—“–ќ… » (можно мен€ть) =====================
static const int   WIN_W = 800;     // ширина окна
static const int   WIN_H = 600;     // высота окна
static const int   TREE_COUNT = 350;     // число деревьев
static const int   GRASS_COUNT = 20000;   // число пучков травы
static const float VIEW_DIST = 90.0f;   // дальность видимости (туман)
static const float GRASS_DIST = 40.0f;   // до какого рассто€ни€ рисуетс€ трава
static const float FOVY = 60.0f;   // угол обзора
static const bool  WATER_BLEND = true;    // полупрозрачна€ вода (false = непрозрачна€, быстрее)
// ≈сли тормозит: уменьши TREE_COUNT до 150, GRASS_COUNT до 6000,
// VIEW_DIST до 60 и GRASS_DIST до 25.
// ====================================================================

static const float PI = 3.14159265f;
static const int   N = 128;               // вершин на сторону карты высот
static const float CELL = 2.0f;           // размер клетки
static const float HALF = (N - 1) * CELL * 0.5f;

static const float FOGR = 0.64f, FOGG = 0.76f, FOGB = 0.86f;

// ---------- шум ----------
static unsigned hash2(int x, int y)
{
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
static float rnd2(int x, int y) { return (hash2(x, y) & 0xFFFF) / 65535.0f; }
static float frand() { return rand() / (float)RAND_MAX; }

static float vnoise(float x, float y)
{
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    float a = rnd2(xi, yi), b = rnd2(xi + 1, yi);
    float c = rnd2(xi, yi + 1), d = rnd2(xi + 1, yi + 1);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
static float fbm(float x, float y)
{
    float v = 0, a = 0.5f;
    for (int i = 0; i < 4; i++) { v += a * vnoise(x, y); x *= 2; y *= 2; a *= 0.5f; }
    return v;
}
// шум, который бесшовно повтор€етс€ (дл€ текстур)
static float tnoise(float x, float y, int px, int py)
{
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    int x0 = ((xi % px) + px) % px, x1 = (x0 + 1) % px;
    int y0 = ((yi % py) + py) % py, y1 = (y0 + 1) % py;
    float a = rnd2(x0, y0), b = rnd2(x1, y0), c = rnd2(x0, y1), d = rnd2(x1, y1);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}

// ---------- рельеф ----------
static float H[N][N];
static float heightAt(float x, float z);

// ---------- ручей (течЄт вдоль оси Z, извиваетс€ по X) ----------
static const float ST_BASE = 38.0f;   // средн€€ позици€ ручь€ по X
static const float ST_HALFW = 3.0f;    // половина ширины русла
static const float ST_BANK = 9.0f;    // ширина берега (плавный переход к рельефу)
static const float ST_WATER = 3.3f;    // половина ширины полосы воды
static float stWater[N];               // уровень воды вдоль ручь€

static float streamX(float z) { return ST_BASE + 16.0f * sinf(z * 0.035f) + 7.0f * sinf(z * 0.1f + 1.0f); }
static float streamDX(float z) { return 16.0f * 0.035f * cosf(z * 0.035f) + 7.0f * 0.1f * cosf(z * 0.1f + 1.0f); }
static float streamDist(float x, float z)   // рассто€ние от точки до оси ручь€
{
    float dx = streamDX(z);
    return fabsf(x - streamX(z)) / sqrtf(1.0f + dx * dx);
}
static float streamLevel(float z)
{
    float t = (z + HALF) / CELL;
    if (t < 0) t = 0;
    if (t > N - 1.001f) t = N - 1.001f;
    int i = (int)t; float f = t - i;
    return stWater[i] + (stWater[i + 1] - stWater[i]) * f;
}

static void buildHeights()
{
    for (int z = 0; z < N; z++)
        for (int x = 0; x < N; x++)
        {
            float wx = x * CELL - HALF, wz = z * CELL - HALF;
            float h = fbm(wx * 0.012f + 10.0f, wz * 0.012f + 10.0f);
            h = (h - 0.4f) * 30.0f;
            float d = sqrtf(wx * wx + wz * wz);
            float k = d / 40.0f; if (k > 1) k = 1;
            k = k * k * (3 - 2 * k);
            H[z][x] = h * k;               // вокруг старта ровна€ пол€нка
        }

    // уровень воды = сглаженна€ высота земли вдоль ручь€
    float h0[N];
    for (int i = 0; i < N; i++)
    {
        float zz = -HALF + i * CELL;
        h0[i] = heightAt(streamX(zz), zz);
    }
    for (int i = 0; i < N; i++)
    {
        float sum = 0; int cnt = 0;
        for (int j = i - 6; j <= i + 6; j++)
            if (j >= 0 && j < N) { sum += h0[j]; cnt++; }
        stWater[i] = sum / cnt - 0.3f;
    }

    // прорезаем русло и формируем берега
    for (int z = 0; z < N; z++)
        for (int x = 0; x < N; x++)
        {
            float wx = x * CELL - HALF, wz = z * CELL - HALF;
            float d = streamDist(wx, wz);
            if (d >= ST_BANK) continue;
            // уровень воды берЄм у ближайшей точки оси ручь€
            float f1 = streamDX(wz);
            float zc = wz + f1 * (wx - streamX(wz)) / (1.0f + f1 * f1);
            float wl = streamLevel(zc);
            float p;
            if (d < ST_HALFW) { float q = d / ST_HALFW; p = wl - 0.7f + 0.85f * q * q; }
            else              p = wl + 0.15f + (d - ST_HALFW) * 0.1f;
            float k = (d - (ST_HALFW + 1.0f)) / (ST_BANK - (ST_HALFW + 1.0f));
            if (k < 0) k = 0;
            if (k > 1) k = 1;
            k = k * k * (3 - 2 * k);
            H[z][x] = p + (H[z][x] - p) * k;
        }
}

static float heightAt(float x, float z)
{
    float gx = (x + HALF) / CELL, gz = (z + HALF) / CELL;
    if (gx < 0) gx = 0; if (gz < 0) gz = 0;
    if (gx > N - 1.001f) gx = N - 1.001f;
    if (gz > N - 1.001f) gz = N - 1.001f;
    int ix = (int)gx, iz = (int)gz;
    float fx = gx - ix, fz = gz - iz;
    float a = H[iz][ix], b = H[iz][ix + 1], c = H[iz + 1][ix], d = H[iz + 1][ix + 1];
    return a + (b - a) * fx + (c - a) * fz + (a - b - c + d) * fx * fz;
}

// ---------- текстуры (генерируютс€ кодом) ----------
static GLuint texGround, texBark, texLeaf, texGrass, texWater;

static GLuint upload(int w, int h, unsigned char* d, bool alpha)
{
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_NEAREST);
    gluBuild2DMipmaps(GL_TEXTURE_2D, alpha ? 4 : 3, w, h,
        alpha ? GL_RGBA : GL_RGB, GL_UNSIGNED_BYTE, d);
    return t;
}

static void makeTextures()
{
    static unsigned char buf[64 * 64 * 4];
    int x, y;

    // земл€ с травой
    for (y = 0; y < 64; y++)
        for (x = 0; x < 64; x++)
        {
            float n = tnoise(x / 8.0f, y / 8.0f, 8, 8) * 0.6f + tnoise(x / 2.0f, y / 2.0f, 32, 32) * 0.4f;
            unsigned char* p = &buf[(y * 64 + x) * 3];
            p[0] = (unsigned char)(45 + 45 * n);
            p[1] = (unsigned char)(95 + 75 * n);
            p[2] = (unsigned char)(30 + 25 * n);
        }
    texGround = upload(64, 64, buf, false);

    // кора
    for (y = 0; y < 32; y++)
        for (x = 0; x < 32; x++)
        {
            float n = tnoise(x * 0.5f, y * 0.125f, 16, 4) * 0.7f + rnd2(x, y) * 0.3f;
            unsigned char* p = &buf[(y * 32 + x) * 3];
            p[0] = (unsigned char)(60 + 70 * n);
            p[1] = (unsigned char)(40 + 40 * n);
            p[2] = (unsigned char)(22 + 22 * n);
        }
    texBark = upload(32, 32, buf, false);

    // хво€
    for (y = 0; y < 64; y++)
        for (x = 0; x < 64; x++)
        {
            float n = tnoise(x / 4.0f, y / 4.0f, 16, 16) * 0.6f + rnd2(x, y) * 0.4f;
            unsigned char* p = &buf[(y * 64 + x) * 3];
            p[0] = (unsigned char)(15 + 30 * n);
            p[1] = (unsigned char)(55 + 70 * n);
            p[2] = (unsigned char)(18 + 25 * n);
        }
    texLeaf = upload(64, 64, buf, false);

    // пучок травинок с прозрачностью
    memset(buf, 0, sizeof(buf));
    for (int i = 0; i < 10; i++)
    {
        float cx = 3.0f + i * 6.2f;
        float hh = 28.0f + rnd2(i, 77) * 34.0f;
        for (y = 0; y < (int)hh && y < 64; y++)
        {
            float f = y / hh;
            float c = cx + sinf(f * 3.0f + i) * 3.0f * f;
            float w = 2.2f * (1 - f) + 0.6f;
            for (x = (int)(c - w - 1); x <= (int)(c + w + 1); x++)
            {
                if (x < 0 || x > 63) continue;
                if (fabsf(x + 0.5f - c) > w) continue;
                unsigned char* p = &buf[(y * 64 + x) * 4];
                p[0] = (unsigned char)(40 + 60 * f);
                p[1] = (unsigned char)(90 + 100 * f);
                p[2] = 30;
                p[3] = 255;
            }
        }
    }
    texGrass = upload(64, 64, buf, true);

    // вода (полупрозрачна€, с р€бью)
    for (y = 0; y < 64; y++)
        for (x = 0; x < 64; x++)
        {
            float n = tnoise(x / 8.0f, y / 4.0f, 8, 16) * 0.5f + tnoise(x / 4.0f, y / 2.0f, 16, 32) * 0.5f;
            float hl = n * n * n * 2.0f; if (hl > 1) hl = 1;
            unsigned char* p = &buf[(y * 64 + x) * 4];
            p[0] = (unsigned char)(30 + 60 * n + 80 * hl);
            p[1] = (unsigned char)(80 + 80 * n + 80 * hl);
            p[2] = (unsigned char)(110 + 70 * n + 60 * hl);
            p[3] = (unsigned char)(150 + 60 * n);
        }
    texWater = upload(64, 64, buf, true);
}

// ---------- геометри€ ----------
static GLuint listTerrain, listTree;
static const float treeHeights[3] = { 7.0f, 9.5f, 12.0f };

static void terrainColor(int ix, int iz, float* r, float* g, float* b)
{
    int x0 = ix > 0 ? ix - 1 : 0, x1 = ix < N - 1 ? ix + 1 : N - 1;
    int z0 = iz > 0 ? iz - 1 : 0, z1 = iz < N - 1 ? iz + 1 : N - 1;
    float nx = (H[iz][x0] - H[iz][x1]) / ((x1 - x0) * CELL);
    float nz = (H[z0][ix] - H[z1][ix]) / ((z1 - z0) * CELL);
    float ny = 1.0f;
    float l = sqrtf(nx * nx + ny * ny + nz * nz);
    nx /= l; ny /= l; nz /= l;
    float lam = nx * 0.45f + ny * 0.80f + nz * 0.35f;   // направление солнца
    if (lam < 0) lam = 0;
    float light = 0.45f + 0.65f * lam;
    if (light > 1.1f) light = 1.1f;
    float v = vnoise(ix * 0.35f, iz * 0.35f);            // п€тна на земле
    float rr = light * (0.85f + 0.25f * v);
    float gg = light * (0.95f + 0.10f * v);
    float bb = light * 0.80f;
    float sd = streamDist(ix * CELL - HALF, iz * CELL - HALF);
    float wet = 1.0f - (sd - 2.0f) / 4.5f;        // мокрый берег у воды
    if (wet > 0)
    {
        if (wet > 1) wet = 1;
        rr += (light * 1.15f - rr) * wet;
        gg += (light * 0.60f - gg) * wet;
        bb += (light * 0.45f - bb) * wet;
    }
    *r = rr; *g = gg; *b = bb;
}

static void buildTerrainList()
{
    listTerrain = glGenLists(1);
    glNewList(listTerrain, GL_COMPILE);
    for (int z = 0; z < N - 1; z++)
    {
        glBegin(GL_TRIANGLE_STRIP);
        for (int x = 0; x < N; x++)
        {
            for (int k = 0; k < 2; k++)
            {
                int zz = z + k;
                float r, g, b;
                terrainColor(x, zz, &r, &g, &b);
                glColor3f(r, g, b);
                glTexCoord2f(x * CELL / 8.0f, zz * CELL / 8.0f);
                glVertex3f(x * CELL - HALF, H[zz][x], zz * CELL - HALF);
            }
        }
        glEnd();
    }
    glEndList();
}

static void coneShape(float y0, float h, float r, int seg)
{
    glBegin(GL_TRIANGLE_FAN);
    glColor3f(1.0f, 1.0f, 1.0f);
    glTexCoord2f(0.5f * 3, 1.0f * 3);
    glVertex3f(0, y0 + h, 0);
    for (int i = 0; i <= seg; i++)
    {
        float a = i * 2.0f * PI / seg;
        glColor3f(0.50f, 0.56f, 0.50f);
        glTexCoord2f(i * 3.0f / seg, 0);
        glVertex3f(cosf(a) * r, y0, sinf(a) * r);
    }
    glEnd();
}

static void trunkShape(float h, float r)
{
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= 6; i++)
    {
        float a = i * 2.0f * PI / 6.0f;
        glColor3f(0.65f, 0.65f, 0.65f);
        glTexCoord2f(i / 3.0f, 0);
        glVertex3f(cosf(a) * r, 0, sinf(a) * r);
        glColor3f(0.9f, 0.9f, 0.9f);
        glTexCoord2f(i / 3.0f, h * 0.4f);
        glVertex3f(cosf(a) * r * 0.65f, h, sinf(a) * r * 0.65f);
    }
    glEnd();
}

static void buildTreeLists()
{
    listTree = glGenLists(3);
    for (int v = 0; v < 3; v++)
    {
        float h = treeHeights[v];
        float trunkH = h * 0.30f;
        float coneH = h * 0.38f;
        glNewList(listTree + v, GL_COMPILE);
        glBindTexture(GL_TEXTURE_2D, texBark);
        trunkShape(trunkH + 0.5f, h * 0.035f);
        glBindTexture(GL_TEXTURE_2D, texLeaf);
        float start = trunkH * 0.7f;
        float span = (h - coneH) - start;
        for (int i = 0; i < 4; i++)
        {
            float y0 = start + span * i / 3.0f;
            float r = h * 0.30f * (1.0f - 0.2f * i);
            coneShape(y0, coneH, r, 8);
        }
        glEndList();
    }
}

// ---------- вода ----------
static float wtX[2][N], wtZ[2][N], wtY[N], wtV[N];

static void buildWaterList()
{
    float sAcc = 0;
    for (int i = 0; i < N; i++)
    {
        float z = -HALF + i * CELL;
        float xc = streamX(z), dx = streamDX(z);
        float len = sqrtf(1.0f + dx * dx);
        float nx = 1.0f / len, nz = -dx / len;     // нормаль к направлению ручь€
        if (i > 0) sAcc += CELL * len;
        wtX[0][i] = xc - nx * ST_WATER; wtZ[0][i] = z - nz * ST_WATER;
        wtX[1][i] = xc + nx * ST_WATER; wtZ[1][i] = z + nz * ST_WATER;
        wtY[i] = stWater[i];
        wtV[i] = sAcc / 6.0f;
    }
}

// ---------- объекты ----------
struct Tree { float x, y, z, s, rot, ph; int v; };
struct Grass { float x, y, z, s, ph, shade, ca, sa; };
static Tree  trees[TREE_COUNT];
static Grass grass[GRASS_COUNT];

static void placeObjects()
{
    srand(1234);
    for (int i = 0; i < TREE_COUNT; i++)
    {
        float x, z;
        do {
            x = (frand() * 2 - 1) * (HALF - 8);
            z = (frand() * 2 - 1) * (HALF - 8);
        } while (sqrtf(x * x + z * z) < 8.0f || streamDist(x, z) < 7.0f);
        trees[i].x = x; trees[i].z = z; trees[i].y = heightAt(x, z) - 0.1f;
        trees[i].s = 0.8f + frand() * 0.6f;
        trees[i].rot = frand() * 360.0f;
        trees[i].ph = frand() * 6.28f;
        trees[i].v = rand() % 3;
    }
    for (int i = 0; i < GRASS_COUNT; i++)
    {
        float x, z;
        do {
            x = (frand() * 2 - 1) * (HALF - 4);
            z = (frand() * 2 - 1) * (HALF - 4);
        } while (streamDist(x, z) < 4.5f);
        float a = frand() * 6.28f;
        grass[i].x = x; grass[i].z = z; grass[i].y = heightAt(x, z) - 0.05f;
        grass[i].s = 0.7f + frand() * 0.8f;
        grass[i].ph = frand() * 6.28f;
        grass[i].shade = 0.65f + frand() * 0.35f;
        grass[i].ca = cosf(a); grass[i].sa = sinf(a);
    }
}

// ---------- окно и ввод ----------
static bool g_run = true, g_active = true;
static int  g_w = WIN_W, g_h = WIN_H;

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m)
    {
    case WM_CLOSE:    g_run = false; return 0;
    case WM_KEYDOWN:  if (w == VK_ESCAPE) g_run = false; return 0;
    case WM_ACTIVATE: g_active = (LOWORD(w) != WA_INACTIVE); return 0;
    case WM_SIZE:     g_w = LOWORD(l); g_h = HIWORD(l); if (g_h < 1) g_h = 1; return 0;
    case WM_ERASEBKGND: return 1;
    }
    return DefWindowProcW(h, m, w, l);
}

static void drawSky(float pitchDeg)
{
    float yh = tanf(pitchDeg * PI / 180.0f) / tanf(FOVY * 0.5f * PI / 180.0f);
    if (yh >= 1.0f) return;
    float y0 = yh < -1.0f ? -1.0f : yh;
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);  glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glDisable(GL_TEXTURE_2D);
    glBegin(GL_QUADS);
    glColor3f(FOGR, FOGG, FOGB);       glVertex2f(-1, y0); glVertex2f(1, y0);
    glColor3f(0.28f, 0.52f, 0.85f);    glVertex2f(1, 1);   glVertex2f(-1, 1);
    glEnd();
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int)
{
    WNDCLASSW wc;
    memset(&wc, 0, sizeof(wc));
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = L"ForestXP";
    RegisterClassW(&wc);

    DWORD style = WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
    RECT rc = { 0, 0, WIN_W, WIN_H };
    AdjustWindowRect(&rc, style, FALSE);
    HWND hwnd = CreateWindowW(L"ForestXP", L"Forest", style, 100, 80,
        rc.right - rc.left, rc.bottom - rc.top,
        NULL, NULL, hInst, NULL);
    HDC dc = GetDC(hwnd);

    PIXELFORMATDESCRIPTOR pfd;
    memset(&pfd, 0, sizeof(pfd));
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    int pf = ChoosePixelFormat(dc, &pfd);
    if (!pf || !SetPixelFormat(dc, pf, &pfd))
    {
        MessageBoxW(NULL, L"OpenGL init failed", L"Error", MB_OK);
        return 1;
    }
    HGLRC rcx = wglCreateContext(dc);
    if (!rcx || !wglMakeCurrent(dc, rcx))
    {
        MessageBoxW(NULL, L"OpenGL init failed", L"Error", MB_OK);
        return 1;
    }

    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);

    buildHeights();
    makeTextures();
    buildTerrainList();
    buildTreeLists();
    placeObjects();
    buildWaterList();

    glClearColor(FOGR, FOGG, FOGB, 1.0f);
    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogf(GL_FOG_START, 20.0f);
    glFogf(GL_FOG_END, VIEW_DIST);
    float fc[4] = { FOGR, FOGG, FOGB, 1.0f };
    glFogfv(GL_FOG_COLOR, fc);
    glHint(GL_FOG_HINT, GL_FASTEST);
    glHint(GL_PERSPECTIVE_CORRECTION_HINT, GL_FASTEST);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glDepthFunc(GL_LEQUAL);

    ShowCursor(FALSE);

    float px = 0, pz = 0, yaw = 0, pitch = 0, eyeY = heightAt(0, 0) + 1.7f;
    bool first = true;
    LARGE_INTEGER freq, last, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&last);
    double time = 0, fpsTimer = 0; int frames = 0;

    while (g_run)
    {
        MSG msg;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        QueryPerformanceCounter(&now);
        float dt = (float)((double)(now.QuadPart - last.QuadPart) / (double)freq.QuadPart);
        last = now;
        if (dt > 0.1f) dt = 0.1f;
        time += dt; fpsTimer += dt; frames++;
        if (fpsTimer >= 1.0)
        {
            wchar_t t[64];
            wsprintfW(t, L"Forest - %d FPS", frames);
            SetWindowTextW(hwnd, t);
            frames = 0; fpsTimer = 0;
        }

        // --- мышь ---
        if (g_active)
        {
            RECT cr; GetClientRect(hwnd, &cr);
            POINT c = { cr.right / 2, cr.bottom / 2 };
            ClientToScreen(hwnd, &c);
            POINT p; GetCursorPos(&p);
            if (!first)
            {
                yaw += (p.x - c.x) * 0.15f;
                pitch += (p.y - c.y) * 0.15f;
                if (pitch > 85) pitch = 85;
                if (pitch < -85) pitch = -85;
            }
            SetCursorPos(c.x, c.y);
            first = false;
        }
        else first = true;

        // --- движение ---
        float yr = yaw * PI / 180.0f;
        float fx = sinf(yr), fz = -cosf(yr);
        float rx = cosf(yr), rz = sinf(yr);
        if (g_active)
        {
            float sp = 4.0f;
            if (GetAsyncKeyState(VK_SHIFT) & 0x8000) sp = 9.0f;
            float mx = 0, mz = 0;
            if (GetAsyncKeyState('W') & 0x8000) { mx += fx; mz += fz; }
            if (GetAsyncKeyState('S') & 0x8000) { mx -= fx; mz -= fz; }
            if (GetAsyncKeyState('D') & 0x8000) { mx += rx; mz += rz; }
            if (GetAsyncKeyState('A') & 0x8000) { mx -= rx; mz -= rz; }
            px += mx * sp * dt; pz += mz * sp * dt;
        }
        float lim = HALF - 6.0f;
        if (px > lim) px = lim; if (px < -lim) px = -lim;
        if (pz > lim) pz = lim; if (pz < -lim) pz = -lim;
        for (int i = 0; i < TREE_COUNT; i++)     // стволы деревьев не пускают
        {
            float dx = px - trees[i].x, dz = pz - trees[i].z;
            float r = 0.8f * trees[i].s;
            float d2 = dx * dx + dz * dz;
            if (d2 < r * r && d2 > 0.00001f)
            {
                float d = sqrtf(d2);
                px = trees[i].x + dx / d * r;
                pz = trees[i].z + dz / d * r;
            }
        }
        float targetY = heightAt(px, pz) + 1.7f;
        eyeY += (targetY - eyeY) * (dt * 12.0f > 1 ? 1 : dt * 12.0f);

        // --- рисование ---
        glViewport(0, 0, g_w, g_h);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        drawSky(pitch);

        float nearP = 0.3f, farP = VIEW_DIST + 40.0f;
        float top = nearP * tanf(FOVY * 0.5f * PI / 180.0f);
        float right = top * (float)g_w / (float)g_h;
        glMatrixMode(GL_PROJECTION); glLoadIdentity();
        glFrustum(-right, right, -top, top, nearP, farP);
        glMatrixMode(GL_MODELVIEW); glLoadIdentity();
        glRotatef(pitch, 1, 0, 0);
        glRotatef(yaw, 0, 1, 0);
        glTranslatef(-px, -eyeY, -pz);

        glEnable(GL_DEPTH_TEST);
        glEnable(GL_FOG);
        glEnable(GL_TEXTURE_2D);

        glBindTexture(GL_TEXTURE_2D, texGround);
        glCallList(listTerrain);

        float vd2 = VIEW_DIST * VIEW_DIST;
        for (int i = 0; i < TREE_COUNT; i++)
        {
            const Tree& t = trees[i];
            float dx = t.x - px, dz = t.z - pz;
            if (dx * dx + dz * dz > vd2) continue;
            if (dx * fx + dz * fz < -8.0f) continue;       // позади - не рисуем
            glPushMatrix();
            glTranslatef(t.x, t.y, t.z);
            glRotatef(sinf((float)time * 1.2f + t.ph) * 1.5f, 1, 0, 0.4f);   // покачивание
            glRotatef(t.rot, 0, 1, 0);
            glScalef(t.s, t.s, t.s);
            glCallList(listTree + t.v);
            glPopMatrix();
        }

        glBindTexture(GL_TEXTURE_2D, texGrass);
        glEnable(GL_ALPHA_TEST);
        glAlphaFunc(GL_GREATER, 0.45f);
        float gd2 = GRASS_DIST * GRASS_DIST;
        glBegin(GL_QUADS);
        for (int i = 0; i < GRASS_COUNT; i++)
        {
            const Grass& g = grass[i];
            float dx = g.x - px, dz = g.z - pz;
            if (dx * dx + dz * dz > gd2) continue;
            if (dx * fx + dz * fz < -2.0f) continue;
            float sw = sinf((float)time * 2.0f + g.ph) * 0.08f * g.s;
            float hw = 0.7f * g.s, hh = 0.9f * g.s;
            float ax = g.ca * hw, az = g.sa * hw;
            glColor3f(g.shade, g.shade, g.shade);
            // перва€ плоскость
            glTexCoord2f(0, 0); glVertex3f(g.x - ax, g.y, g.z - az);
            glTexCoord2f(1, 0); glVertex3f(g.x + ax, g.y, g.z + az);
            glTexCoord2f(1, 1); glVertex3f(g.x + ax + sw, g.y + hh, g.z + az);
            glTexCoord2f(0, 1); glVertex3f(g.x - ax + sw, g.y + hh, g.z - az);
            // втора€ плоскость крест-накрест
            glTexCoord2f(0, 0); glVertex3f(g.x + az, g.y, g.z - ax);
            glTexCoord2f(1, 0); glVertex3f(g.x - az, g.y, g.z + ax);
            glTexCoord2f(1, 1); glVertex3f(g.x - az + sw, g.y + hh, g.z + ax);
            glTexCoord2f(0, 1); glVertex3f(g.x + az + sw, g.y + hh, g.z - ax);
        }
        glEnd();
        glDisable(GL_ALPHA_TEST);

        // ручей: рисуютс€ только ближние участки, р€бь бежит за счЄт сдвига текстурных координат
        if (WATER_BLEND)
        {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
        }
        glBindTexture(GL_TEXTURE_2D, texWater);
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        float flow = (float)time * 0.35f;
        float wd2 = (VIEW_DIST + 8.0f) * (VIEW_DIST + 8.0f);
        glBegin(GL_QUADS);
        for (int i = 0; i < N - 1; i++)
        {
            float dx = wtX[0][i] - px, dz = wtZ[0][i] - pz;
            if (dx * dx + dz * dz > wd2) continue;
            if (dx * fx + dz * fz < -12.0f) continue;
            glTexCoord2f(0.0f, wtV[i] - flow);     glVertex3f(wtX[0][i], wtY[i], wtZ[0][i]);
            glTexCoord2f(1.0f, wtV[i] - flow);     glVertex3f(wtX[1][i], wtY[i], wtZ[1][i]);
            glTexCoord2f(1.0f, wtV[i + 1] - flow); glVertex3f(wtX[1][i + 1], wtY[i + 1], wtZ[1][i + 1]);
            glTexCoord2f(0.0f, wtV[i + 1] - flow); glVertex3f(wtX[0][i + 1], wtY[i + 1], wtZ[0][i + 1]);
        }
        glEnd();
        if (WATER_BLEND)
        {
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }

        SwapBuffers(dc);

        Sleep(0);
    }

    ShowCursor(TRUE);
    wglMakeCurrent(NULL, NULL);
    wglDeleteContext(rcx);
    ReleaseDC(hwnd, dc);
    DestroyWindow(hwnd);
    return 0;
}