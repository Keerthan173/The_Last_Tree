/*
 * ============================================================================
 *  "THE LAST TREE" — A 5-Minute OpenGL Visual Story
 * ============================================================================
 *  A powerful environmental narrative told through OpenGL animation.
 *  
 *  SCENES:
 *    Scene 1 (0:00-1:00) — "A Living World"     : Lush forest, birds, river
 *    Scene 2 (1:00-2:00) — "Destruction Begins"  : Machines arrive, trees fall
 *    Scene 3 (2:00-3:00) — "Collapse"            : Buildings replace nature
 *    Scene 4 (3:00-4:00) — "The Last Tree"       : One tree remains, glowing
 *    Scene 5 (4:00-5:00) — "Hope & Restoration"  : Regrowth, sky clears
 *
 *  COMPILE:
 *    Linux:   gcc the_last_tree.c -o the_last_tree -lGL -lGLU -lglut -lm
 *    macOS:   gcc the_last_tree.c -o the_last_tree -framework OpenGL -framework GLUT -lm
 *    Windows: gcc the_last_tree.c -o the_last_tree -lopengl32 -lglu32 -lfreeglut -lm
 *
 *  CONTROLS:
 *    SPACE     — Pause / Resume
 *    R         — Restart from beginning
 *    1-5       — Jump to Scene 1-5
 *    +/-       — Speed up / Slow down
 *    ESC       — Exit
 *    F         — Toggle fullscreen
 * ============================================================================
 */

#include <GL/glut.h>
#include <GL/glu.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ── Constants ─────────────────────────────────────────────────────────────── */
#define PI              3.14159265358979323846
#define WINDOW_W        1280
#define WINDOW_H        720
#define MAX_TREES       30
#define MAX_BIRDS       12
#define MAX_PARTICLES   300
#define MAX_BUILDINGS   20
#define MAX_LEAVES      100
#define MAX_RAIN        200
#define MAX_GRASS       60
#define MAX_CLOUDS      8
#define MAX_STARS       80

#define SCENE_DURATION  60.0f   /* seconds per scene */
#define TOTAL_DURATION  300.0f  /* 5 minutes total */
#define FADE_DURATION   2.0f    /* scene transition fade */

/* ── Structures ────────────────────────────────────────────────────────────── */
typedef struct {
    float x, y, z;
} Vec3;

typedef struct {
    Vec3 pos;
    float height;
    float radius;
    float swayPhase;
    float swayAmount;
    int   alive;          /* 1=standing, 0=fallen */
    float fallAngle;      /* rotation when falling */
    float fallTime;       /* when tree starts falling (-1 if not) */
    float leafColor[3];
    float trunkColor[3];
    float glowIntensity;  /* for the last tree */
    int   isLastTree;
    int   regrowing;      /* scene 5 regrowth */
    float regrowScale;
} Tree;

typedef struct {
    Vec3 pos;
    Vec3 vel;
    float wingPhase;
    float size;
    int   alive;
    float color[3];
} Bird;

typedef struct {
    Vec3  pos;
    Vec3  vel;
    float life;
    float maxLife;
    float size;
    float color[4];
    int   active;
    int   type;  /* 0=smoke, 1=leaf, 2=rain, 3=sparkle */
} Particle;

typedef struct {
    Vec3  pos;
    float width, height, depth;
    float targetHeight;
    float currentHeight;
    float riseTime;
    float color[3];
    int   active;
    int   hasWindows;
} Building;

typedef struct {
    Vec3  pos;
    float width, depth;
    float speed;
    float color[3];
} Machine;

typedef struct {
    Vec3  pos;
    float size;
    float brightness;
    float twinkle;
} Star;

typedef struct {
    Vec3  pos;
    float scaleX, scaleY;
    float speed;
    float opacity;
} Cloud;

/* ── Camera ────────────────────────────────────────────────────────────────── */
typedef struct {
    Vec3  eye;
    Vec3  target;
    Vec3  up;
    /* Interpolation targets */
    Vec3  eyeTarget;
    Vec3  lookTarget;
    float fov;
    float targetFov;
    float shakeAmount;
    float shakeTime;
} Camera;

/* ── Global State ──────────────────────────────────────────────────────────── */
static float gTime         = 0.0f;   /* global elapsed time */
static float gSpeed        = 1.0f;   /* time multiplier */
static int   gPaused       = 0;
static int   gCurrentScene = 1;      /* 1-5 */
static float gSceneTime    = 0.0f;   /* time within current scene */
static float gFadeAlpha    = 0.0f;   /* for fade transitions */
static int   gFading       = 0;
static int   gFullscreen   = 0;
static int   gWindowW      = WINDOW_W;
static int   gWindowH      = WINDOW_H;
static int   gLastTime     = 0;
static float gDeltaTime    = 0.0f;

/* Sky colors per scene: {r,g,b} for top and bottom */
static float gSkyTop[3], gSkyBot[3];
static float gTargetSkyTop[3], gTargetSkyBot[3];
static float gAmbientLight[4];
static float gSunPos[3];

/* Ground color */
static float gGroundColor[3];
static float gTargetGroundColor[3];

/* Objects */
static Tree      gTrees[MAX_TREES];
static int       gNumTrees = 0;
static Bird      gBirds[MAX_BIRDS];
static int       gNumBirds = 0;
static Particle  gParticles[MAX_PARTICLES];
static Building  gBuildings[MAX_BUILDINGS];
static int       gNumBuildings = 0;
static Machine   gMachines[4];
static int       gNumMachines = 0;
static Star      gStars[MAX_STARS];
static Cloud     gClouds[MAX_CLOUDS];
static Camera    gCamera;

/* Scene 5 regrowth */
static float gRegrowthProgress = 0.0f;
static int   gChildVisible     = 0;
static float gChildX           = 0.0f;

/* River */
static float gRiverFlow = 0.0f;
static float gRiverAlpha = 1.0f;

/* Narration text */
static const char* gNarrationText = "";
static float gNarrationAlpha = 0.0f;
static float gMoralAlpha     = 0.0f;

/* ── Utility Functions ─────────────────────────────────────────────────────── */

static float randf(void) {
    return (float)rand() / (float)RAND_MAX;
}

static float randfRange(float mn, float mx) {
    return mn + randf() * (mx - mn);
}

static float lerpf(float a, float b, float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return a + (b - a) * t;
}

static void lerpVec3(float* out, const float* a, const float* b, float t) {
    out[0] = lerpf(a[0], b[0], t);
    out[1] = lerpf(a[1], b[1], t);
    out[2] = lerpf(a[2], b[2], t);
}

static float smoothstep(float edge0, float edge1, float x) {
    float t = (x - edge0) / (edge1 - edge0);
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return t * t * (3.0f - 2.0f * t);
}

static float easeInOut(float t) {
    return t * t * (3.0f - 2.0f * t);
}

static float easeOutBounce(float t) {
    if (t < 1.0f / 2.75f) {
        return 7.5625f * t * t;
    } else if (t < 2.0f / 2.75f) {
        t -= 1.5f / 2.75f;
        return 7.5625f * t * t + 0.75f;
    } else if (t < 2.5f / 2.75f) {
        t -= 2.25f / 2.75f;
        return 7.5625f * t * t + 0.9375f;
    } else {
        t -= 2.625f / 2.75f;
        return 7.5625f * t * t + 0.984375f;
    }
}

/* ── Text Rendering ────────────────────────────────────────────────────────── */

static void renderBitmapString(float x, float y, void* font, const char* str) {
    const char* c;
    glRasterPos2f(x, y);
    for (c = str; *c != '\0'; c++) {
        glutBitmapCharacter(font, *c);
    }
}

static void drawText2D(const char* text, float x, float y, float r, float g,
                        float b, float a, void* font) {
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, gWindowW, 0, gWindowH);
    
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    
    glColor4f(r, g, b, a);
    glRasterPos2f(x, y);
    
    const char* c;
    for (c = text; *c; c++) {
        glutBitmapCharacter(font, *c);
    }
    
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    
    glEnable(GL_DEPTH_TEST);
}

/* Draw centered text */
static void drawCenteredText(const char* text, float y, float r, float g,
                              float b, float a, void* font) {
    int len = glutBitmapLength(font, (const unsigned char*)text);
    float x = (gWindowW - len) / 2.0f;
    drawText2D(text, x, y, r, g, b, a, font);
}

/* Draw large title with shadow */
static void drawTitle(const char* text, float y, float r, float g, float b,
                       float a) {
    /* Shadow */
    drawCenteredText(text, y - 2, 0, 0, 0, a * 0.5f,
                     GLUT_BITMAP_TIMES_ROMAN_24);
    /* Main */
    drawCenteredText(text, y, r, g, b, a, GLUT_BITMAP_TIMES_ROMAN_24);
}

/* ── Primitive Drawing ─────────────────────────────────────────────────────── */

static void drawCylinder(float radius, float height, int slices) {
    GLUquadric* q = gluNewQuadric();
    gluQuadricNormals(q, GLU_SMOOTH);
    glPushMatrix();
    glRotatef(-90, 1, 0, 0);
    gluCylinder(q, radius, radius * 0.8f, height, slices, 1);
    gluDeleteQuadric(q);
    glPopMatrix();
}

static void drawCone(float radius, float height, int slices) {
    GLUquadric* q = gluNewQuadric();
    gluQuadricNormals(q, GLU_SMOOTH);
    glPushMatrix();
    glRotatef(-90, 1, 0, 0);
    gluCylinder(q, radius, 0.0f, height, slices, 1);
    /* Bottom cap */
    gluDisk(q, 0, radius, slices, 1);
    gluDeleteQuadric(q);
    glPopMatrix();
}

static void drawSphere(float radius, int slices, int stacks) {
    GLUquadric* q = gluNewQuadric();
    gluQuadricNormals(q, GLU_SMOOTH);
    gluSphere(q, radius, slices, stacks);
    gluDeleteQuadric(q);
}

static void drawCube(float sx, float sy, float sz) {
    glPushMatrix();
    glScalef(sx, sy, sz);
    glutSolidCube(1.0);
    glPopMatrix();
}

static void drawDisk(float innerR, float outerR, int slices) {
    GLUquadric* q = gluNewQuadric();
    gluQuadricNormals(q, GLU_SMOOTH);
    glPushMatrix();
    glRotatef(-90, 1, 0, 0);
    gluDisk(q, innerR, outerR, slices, 1);
    gluDeleteQuadric(q);
    glPopMatrix();
}

/* ── Initialization ────────────────────────────────────────────────────────── */

static void initTrees(void) {
    int i;
    gNumTrees = 25;
    for (i = 0; i < gNumTrees; i++) {
        gTrees[i].pos.x = randfRange(-18.0f, 18.0f);
        gTrees[i].pos.y = 0.0f;
        gTrees[i].pos.z = randfRange(-25.0f, 5.0f);
        gTrees[i].height = randfRange(2.5f, 5.0f);
        gTrees[i].radius = randfRange(0.15f, 0.3f);
        gTrees[i].swayPhase = randf() * 2.0f * PI;
        gTrees[i].swayAmount = randfRange(2.0f, 5.0f);
        gTrees[i].alive = 1;
        gTrees[i].fallAngle = 0.0f;
        gTrees[i].fallTime = -1.0f;
        gTrees[i].leafColor[0] = randfRange(0.05f, 0.15f);
        gTrees[i].leafColor[1] = randfRange(0.55f, 0.85f);
        gTrees[i].leafColor[2] = randfRange(0.02f, 0.12f);
        gTrees[i].trunkColor[0] = randfRange(0.30f, 0.45f);
        gTrees[i].trunkColor[1] = randfRange(0.18f, 0.28f);
        gTrees[i].trunkColor[2] = randfRange(0.04f, 0.10f);
        gTrees[i].glowIntensity = 0.0f;
        gTrees[i].isLastTree = 0;
        gTrees[i].regrowing = 0;
        gTrees[i].regrowScale = 0.0f;
    }
    /* Designate tree index 12 as "the last tree" — center position */
    gTrees[12].pos.x = 0.0f;
    gTrees[12].pos.z = -10.0f;
    gTrees[12].height = 4.5f;
    gTrees[12].isLastTree = 1;
    gTrees[12].leafColor[0] = 0.05f;
    gTrees[12].leafColor[1] = 0.75f;
    gTrees[12].leafColor[2] = 0.08f;
}

static void initBirds(void) {
    int i;
    gNumBirds = 8;
    for (i = 0; i < gNumBirds; i++) {
        gBirds[i].pos.x = randfRange(-15.0f, 15.0f);
        gBirds[i].pos.y = randfRange(6.0f, 12.0f);
        gBirds[i].pos.z = randfRange(-20.0f, 0.0f);
        gBirds[i].vel.x = randfRange(-2.0f, 2.0f);
        gBirds[i].vel.y = randfRange(-0.5f, 0.5f);
        gBirds[i].vel.z = randfRange(-1.0f, 1.0f);
        gBirds[i].wingPhase = randf() * 2.0f * PI;
        gBirds[i].size = randfRange(0.2f, 0.4f);
        gBirds[i].alive = 1;
        gBirds[i].color[0] = randfRange(0.2f, 0.4f);
        gBirds[i].color[1] = randfRange(0.15f, 0.35f);
        gBirds[i].color[2] = randfRange(0.1f, 0.3f);
    }
}

static void initBuildings(void) {
    int i;
    gNumBuildings = 15;
    for (i = 0; i < gNumBuildings; i++) {
        gBuildings[i].pos.x = randfRange(-16.0f, 16.0f);
        gBuildings[i].pos.y = 0.0f;
        gBuildings[i].pos.z = randfRange(-22.0f, 2.0f);
        gBuildings[i].width = randfRange(1.5f, 3.5f);
        gBuildings[i].depth = randfRange(1.5f, 3.5f);
        gBuildings[i].targetHeight = randfRange(4.0f, 12.0f);
        gBuildings[i].currentHeight = 0.0f;
        gBuildings[i].riseTime = -1.0f;
        gBuildings[i].color[0] = randfRange(0.4f, 0.6f);
        gBuildings[i].color[1] = randfRange(0.4f, 0.55f);
        gBuildings[i].color[2] = randfRange(0.4f, 0.55f);
        gBuildings[i].active = 0;
        gBuildings[i].hasWindows = (randf() > 0.3f) ? 1 : 0;
    }
    /* Keep buildings away from the last tree */
    gBuildings[0].pos.x = -8.0f;  gBuildings[0].pos.z = -8.0f;
    gBuildings[1].pos.x = 8.0f;   gBuildings[1].pos.z = -8.0f;
    gBuildings[2].pos.x = -5.0f;  gBuildings[2].pos.z = -15.0f;
    gBuildings[3].pos.x = 6.0f;   gBuildings[3].pos.z = -14.0f;
    gBuildings[4].pos.x = -12.0f; gBuildings[4].pos.z = -12.0f;
}

static void initMachines(void) {
    gNumMachines = 3;
    int i;
    /* Color palette: dark gray, brown, near-black */
    float machineColors[][3] = {
        {0.18f, 0.18f, 0.20f},  /* dark gray/black */
        {0.35f, 0.22f, 0.10f},  /* dark brown */
        {0.25f, 0.25f, 0.22f},  /* charcoal gray */
    };
    for (i = 0; i < gNumMachines; i++) {
        gMachines[i].pos.x = 20.0f + i * 4.0f;
        gMachines[i].pos.y = 0.0f;
        gMachines[i].pos.z = randfRange(-15.0f, -5.0f);
        gMachines[i].width = 2.2f;
        gMachines[i].depth = 3.2f;
        gMachines[i].speed = randfRange(1.5f, 3.0f);
        gMachines[i].color[0] = machineColors[i][0];
        gMachines[i].color[1] = machineColors[i][1];
        gMachines[i].color[2] = machineColors[i][2];
    }
}

static void initParticles(void) {
    int i;
    for (i = 0; i < MAX_PARTICLES; i++) {
        gParticles[i].active = 0;
    }
}

static void initStars(void) {
    int i;
    for (i = 0; i < MAX_STARS; i++) {
        float theta = randf() * 2.0f * PI;
        float phi = randf() * PI * 0.4f; /* upper hemisphere */
        float r = 50.0f;
        gStars[i].pos.x = r * sinf(phi) * cosf(theta);
        gStars[i].pos.y = r * cosf(phi) + 5.0f;
        gStars[i].pos.z = r * sinf(phi) * sinf(theta);
        gStars[i].size = randfRange(1.0f, 3.0f);
        gStars[i].brightness = randf();
        gStars[i].twinkle = randf() * PI * 2.0f;
    }
}

static void initClouds(void) {
    int i;
    for (i = 0; i < MAX_CLOUDS; i++) {
        gClouds[i].pos.x = randfRange(-30.0f, 30.0f);
        gClouds[i].pos.y = randfRange(12.0f, 18.0f);
        gClouds[i].pos.z = randfRange(-35.0f, -10.0f);
        gClouds[i].scaleX = randfRange(3.0f, 8.0f);
        gClouds[i].scaleY = randfRange(1.0f, 2.5f);
        gClouds[i].speed = randfRange(0.2f, 0.8f);
        gClouds[i].opacity = randfRange(0.4f, 0.8f);
    }
}

static void initCamera(void) {
    gCamera.eye.x = 0.0f;
    gCamera.eye.y = 5.0f;
    gCamera.eye.z = 15.0f;
    gCamera.target.x = 0.0f;
    gCamera.target.y = 3.0f;
    gCamera.target.z = -10.0f;
    gCamera.up.x = 0.0f;
    gCamera.up.y = 1.0f;
    gCamera.up.z = 0.0f;
    gCamera.eyeTarget = gCamera.eye;
    gCamera.lookTarget = gCamera.target;
    gCamera.fov = 60.0f;
    gCamera.targetFov = 60.0f;
    gCamera.shakeAmount = 0.0f;
    gCamera.shakeTime = 0.0f;
}

static void initAll(void) {
    srand((unsigned)time(NULL));
    initTrees();
    initBirds();
    initBuildings();
    initMachines();
    initParticles();
    initStars();
    initClouds();
    initCamera();
    
    gTime = 0.0f;
    gCurrentScene = 1;
    gSceneTime = 0.0f;
    gFadeAlpha = 1.0f; /* Start with fade-in */
    gFading = 1;
    gRegrowthProgress = 0.0f;
    gChildVisible = 0;
    gRiverFlow = 0.0f;
    gRiverAlpha = 1.0f;
    gNarrationAlpha = 0.0f;
    gMoralAlpha = 0.0f;
    
    /* Initial sky */
    gSkyTop[0] = 0.3f; gSkyTop[1] = 0.5f; gSkyTop[2] = 0.9f;
    gSkyBot[0] = 0.6f; gSkyBot[1] = 0.8f; gSkyBot[2] = 1.0f;
    gTargetSkyTop[0] = 0.3f; gTargetSkyTop[1] = 0.5f; gTargetSkyTop[2] = 0.9f;
    gTargetSkyBot[0] = 0.6f; gTargetSkyBot[1] = 0.8f; gTargetSkyBot[2] = 1.0f;
    
    gGroundColor[0] = 0.2f; gGroundColor[1] = 0.55f; gGroundColor[2] = 0.15f;
    gTargetGroundColor[0] = 0.2f; gTargetGroundColor[1] = 0.55f;
    gTargetGroundColor[2] = 0.15f;
}

/* ── Particle System ───────────────────────────────────────────────────────── */

static int findFreeParticle(void) {
    int i;
    for (i = 0; i < MAX_PARTICLES; i++) {
        if (!gParticles[i].active) return i;
    }
    return -1;
}

static void spawnSmoke(float x, float y, float z) {
    int idx = findFreeParticle();
    if (idx < 0) return;
    Particle* p = &gParticles[idx];
    p->active = 1;
    p->type = 0;
    p->pos.x = x + randfRange(-0.5f, 0.5f);
    p->pos.y = y;
    p->pos.z = z + randfRange(-0.5f, 0.5f);
    p->vel.x = randfRange(-0.3f, 0.3f);
    p->vel.y = randfRange(0.5f, 2.0f);
    p->vel.z = randfRange(-0.3f, 0.3f);
    p->life = 0.0f;
    p->maxLife = randfRange(2.0f, 5.0f);
    p->size = randfRange(0.3f, 0.8f);
    p->color[0] = randfRange(0.3f, 0.5f);
    p->color[1] = randfRange(0.3f, 0.45f);
    p->color[2] = randfRange(0.3f, 0.4f);
    p->color[3] = randfRange(0.4f, 0.7f);
}

static void spawnLeaf(float x, float y, float z) {
    int idx = findFreeParticle();
    if (idx < 0) return;
    Particle* p = &gParticles[idx];
    p->active = 1;
    p->type = 1;
    p->pos.x = x + randfRange(-0.5f, 0.5f);
    p->pos.y = y;
    p->pos.z = z + randfRange(-0.5f, 0.5f);
    p->vel.x = randfRange(-0.5f, 0.5f);
    p->vel.y = randfRange(-1.5f, -0.5f);
    p->vel.z = randfRange(-0.3f, 0.3f);
    p->life = 0.0f;
    p->maxLife = randfRange(3.0f, 6.0f);
    p->size = randfRange(0.08f, 0.15f);
    p->color[0] = randfRange(0.05f, 0.2f);
    p->color[1] = randfRange(0.6f, 0.9f);
    p->color[2] = randfRange(0.0f, 0.1f);
    p->color[3] = 1.0f;
}

static void spawnRain(float x, float z) {
    int idx = findFreeParticle();
    if (idx < 0) return;
    Particle* p = &gParticles[idx];
    p->active = 1;
    p->type = 2;
    p->pos.x = x;
    p->pos.y = randfRange(10.0f, 18.0f);
    p->pos.z = z;
    p->vel.x = randfRange(-0.2f, 0.2f);
    p->vel.y = randfRange(-12.0f, -8.0f);
    p->vel.z = randfRange(-0.1f, 0.1f);
    p->life = 0.0f;
    p->maxLife = 2.0f;
    p->size = 0.03f;
    p->color[0] = 0.5f; p->color[1] = 0.6f;
    p->color[2] = 0.9f; p->color[3] = 0.6f;
}

static void spawnSparkle(float x, float y, float z) {
    int idx = findFreeParticle();
    if (idx < 0) return;
    Particle* p = &gParticles[idx];
    p->active = 1;
    p->type = 3;
    p->pos.x = x + randfRange(-0.3f, 0.3f);
    p->pos.y = y + randfRange(0.0f, 0.5f);
    p->pos.z = z + randfRange(-0.3f, 0.3f);
    p->vel.x = randfRange(-0.5f, 0.5f);
    p->vel.y = randfRange(1.0f, 3.0f);
    p->vel.z = randfRange(-0.5f, 0.5f);
    p->life = 0.0f;
    p->maxLife = randfRange(1.0f, 2.5f);
    p->size = randfRange(0.05f, 0.12f);
    p->color[0] = 1.0f; p->color[1] = 1.0f;
    p->color[2] = 0.6f; p->color[3] = 1.0f;
}

static void updateParticles(float dt) {
    int i;
    for (i = 0; i < MAX_PARTICLES; i++) {
        if (!gParticles[i].active) continue;
        Particle* p = &gParticles[i];
        p->life += dt;
        if (p->life >= p->maxLife) {
            p->active = 0;
            continue;
        }
        p->pos.x += p->vel.x * dt;
        p->pos.y += p->vel.y * dt;
        p->pos.z += p->vel.z * dt;
        
        if (p->type == 0) { /* smoke rises, expands */
            p->size += dt * 0.3f;
            p->color[3] = (1.0f - p->life / p->maxLife) * 0.6f;
            p->vel.y *= 0.99f;
        }
        else if (p->type == 1) { /* leaf: sway and fall */
            p->vel.x += sinf(gTime * 3.0f + p->pos.y) * dt * 2.0f;
            p->color[3] = 1.0f - (p->life / p->maxLife);
            if (p->pos.y < 0.0f) p->active = 0;
        }
        else if (p->type == 2) { /* rain: fall fast */
            if (p->pos.y < 0.0f) p->active = 0;
        }
        else if (p->type == 3) { /* sparkle */
            p->vel.y -= dt * 1.5f;
            p->color[3] = (1.0f - p->life / p->maxLife);
            p->size *= 0.995f;
        }
    }
}

static void drawParticles(void) {
    int i;
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    for (i = 0; i < MAX_PARTICLES; i++) {
        if (!gParticles[i].active) continue;
        Particle* p = &gParticles[i];
        
        glPushMatrix();
        glTranslatef(p->pos.x, p->pos.y, p->pos.z);
        
        if (p->type == 0) { /* smoke: billboarded quad */
            glColor4f(p->color[0], p->color[1], p->color[2], p->color[3]);
            float s = p->size;
            /* Billboard: face camera */
            float mv[16];
            glGetFloatv(GL_MODELVIEW_MATRIX, mv);
            /* Reset rotation part */
            mv[0] = 1; mv[1] = 0; mv[2] = 0;
            mv[4] = 0; mv[5] = 1; mv[6] = 0;
            mv[8] = 0; mv[9] = 0; mv[10] = 1;
            
            glBegin(GL_QUADS);
            glVertex3f(-s, -s, 0);
            glVertex3f( s, -s, 0);
            glVertex3f( s,  s, 0);
            glVertex3f(-s,  s, 0);
            glEnd();
        }
        else if (p->type == 1) { /* leaf: small diamond */
            glColor4f(p->color[0], p->color[1], p->color[2], p->color[3]);
            float s = p->size;
            float angle = gTime * 180.0f + i * 45.0f;
            glRotatef(angle, 0, 1, 0);
            glRotatef(angle * 0.7f, 1, 0, 0);
            glBegin(GL_TRIANGLES);
            glVertex3f(0, s, 0);
            glVertex3f(-s * 0.5f, 0, 0);
            glVertex3f(s * 0.5f, 0, 0);
            glEnd();
        }
        else if (p->type == 2) { /* rain: line */
            glColor4f(p->color[0], p->color[1], p->color[2], p->color[3]);
            glBegin(GL_LINES);
            glVertex3f(0, 0, 0);
            glVertex3f(p->vel.x * 0.02f, p->vel.y * 0.04f, p->vel.z * 0.02f);
            glEnd();
        }
        else if (p->type == 3) { /* sparkle: point */
            glColor4f(p->color[0], p->color[1], p->color[2], p->color[3]);
            glPointSize(p->size * 30.0f);
            glBegin(GL_POINTS);
            glVertex3f(0, 0, 0);
            glEnd();
        }
        
        glPopMatrix();
    }
    
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

/* ── Drawing Functions ─────────────────────────────────────────────────────── */

static void drawSky(void) {
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(-1, 1, -1, 1);
    
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    
    glBegin(GL_QUADS);
    /* Bottom */
    glColor3f(gSkyBot[0], gSkyBot[1], gSkyBot[2]);
    glVertex2f(-1, -1);
    glVertex2f( 1, -1);
    /* Top */
    glColor3f(gSkyTop[0], gSkyTop[1], gSkyTop[2]);
    glVertex2f( 1,  1);
    glVertex2f(-1,  1);
    glEnd();
    
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

static void drawStars(float alpha) {
    if (alpha <= 0.01f) return;
    int i;
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    
    glPointSize(2.0f);
    glBegin(GL_POINTS);
    for (i = 0; i < MAX_STARS; i++) {
        float twinkle = 0.5f + 0.5f * sinf(gTime * 2.0f + gStars[i].twinkle);
        float b = gStars[i].brightness * twinkle * alpha;
        glColor4f(1, 1, 0.9f, b);
        glVertex3f(gStars[i].pos.x, gStars[i].pos.y, gStars[i].pos.z);
    }
    glEnd();
    
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

static void drawSun(void) {
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    
    glPushMatrix();
    glTranslatef(gSunPos[0], gSunPos[1], gSunPos[2]);
    
    /* Sun glow */
    glColor4f(1.0f, 0.95f, 0.4f, 0.3f);
    drawSphere(3.0f, 16, 16);
    
    /* Sun core */
    glColor4f(1.0f, 0.95f, 0.7f, 0.9f);
    drawSphere(1.8f, 16, 16);
    
    glPopMatrix();
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

static void drawMoon(float alpha) {
    if (alpha <= 0.01f) return;
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    glPushMatrix();
    glTranslatef(10.0f, 16.0f, -30.0f);
    glColor4f(0.9f, 0.9f, 0.8f, alpha);
    drawSphere(2.0f, 16, 16);
    glPopMatrix();
    
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

static void drawClouds(void) {
    int i;
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    for (i = 0; i < MAX_CLOUDS; i++) {
        Cloud* c = &gClouds[i];
        glPushMatrix();
        glTranslatef(c->pos.x, c->pos.y, c->pos.z);
        glScalef(c->scaleX, c->scaleY, 2.0f);
        
        float gray;
        if (gCurrentScene >= 3 && gCurrentScene <= 4) {
            gray = 0.35f;
        } else {
            gray = 0.9f;
        }
        glColor4f(gray, gray, gray, c->opacity);
        drawSphere(1.0f, 12, 8);
        
        glTranslatef(0.7f, -0.1f, 0.0f);
        glColor4f(gray, gray, gray, c->opacity * 0.8f);
        drawSphere(0.8f, 10, 6);
        
        glTranslatef(-1.4f, 0.0f, 0.0f);
        glColor4f(gray, gray, gray, c->opacity * 0.7f);
        drawSphere(0.7f, 10, 6);
        
        glPopMatrix();
    }
    
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

static void drawGround(void) {
    float mat_diff[4] = {gGroundColor[0], gGroundColor[1], gGroundColor[2], 1.0f};
    float mat_amb[4]  = {gGroundColor[0]*0.5f, gGroundColor[1]*0.5f,
                         gGroundColor[2]*0.5f, 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, mat_diff);
    glMaterialfv(GL_FRONT, GL_AMBIENT, mat_amb);
    
    glPushMatrix();
    glTranslatef(0, -0.05f, 0);
    glBegin(GL_QUADS);
    glNormal3f(0, 1, 0);
    glVertex3f(-30, 0, 10);
    glVertex3f( 30, 0, 10);
    glVertex3f( 30, 0, -40);
    glVertex3f(-30, 0, -40);
    glEnd();
    glPopMatrix();
    
    /* Cracked ground overlay in scenes 3-4 */
    if (gCurrentScene >= 3 && gCurrentScene <= 4) {
        float crackAlpha = (gCurrentScene == 3) ?
            smoothstep(0.0f, SCENE_DURATION, gSceneTime) : 1.0f;
        if (gCurrentScene == 4 && gSceneTime > SCENE_DURATION * 0.5f) {
            /* Cracks intensify around the last tree */
        }
        glDisable(GL_LIGHTING);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.25f, 0.18f, 0.1f, crackAlpha * 0.3f);
        
        /* Draw crack lines */
        glLineWidth(2.0f);
        glBegin(GL_LINES);
        int j;
        for (j = 0; j < 20; j++) {
            float cx = sinf(j * 1.7f) * 15.0f;
            float cz = cosf(j * 2.3f) * 20.0f - 10.0f;
            glVertex3f(cx, 0.02f, cz);
            glVertex3f(cx + sinf(j * 3.1f) * 3.0f, 0.02f,
                       cz + cosf(j * 2.7f) * 3.0f);
        }
        glEnd();
        glLineWidth(1.0f);
        
        glDisable(GL_BLEND);
        glEnable(GL_LIGHTING);
    }
}

static void drawRiver(void) {
    if (gRiverAlpha < 0.01f) return;
    
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    /* Animated river with flowing effect */
    int i;
    float riverZ = -12.0f;
    float riverWidth = 2.0f;
    
    glBegin(GL_QUAD_STRIP);
    for (i = 0; i <= 40; i++) {
        float t = (float)i / 40.0f;
        float x = -20.0f + t * 40.0f;
        float wave = sinf(x * 0.5f + gRiverFlow * 3.0f) * 0.8f;
        float shimmer = 0.05f * sinf(x * 2.0f + gRiverFlow * 5.0f);
        
        glColor4f(0.15f + shimmer, 0.35f + shimmer, 0.7f + shimmer,
                  gRiverAlpha * 0.7f);
        glVertex3f(x, 0.03f, riverZ + wave - riverWidth * 0.5f);
        glColor4f(0.2f + shimmer, 0.4f + shimmer, 0.75f + shimmer,
                  gRiverAlpha * 0.8f);
        glVertex3f(x, 0.03f, riverZ + wave + riverWidth * 0.5f);
    }
    glEnd();
    
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

static void drawTree(Tree* tree) {
    if (!tree->alive && tree->fallAngle >= 89.0f &&
        !tree->isLastTree && !tree->regrowing) return;
    
    float scale = tree->regrowing ? tree->regrowScale : 1.0f;
    if (scale < 0.01f && tree->regrowing) return;
    
    glPushMatrix();
    glTranslatef(tree->pos.x, tree->pos.y, tree->pos.z);
    
    /* Fall animation */
    if (!tree->alive && tree->fallAngle < 90.0f) {
        float fallDir = (tree->pos.x > 0) ? 1.0f : -1.0f;
        glRotatef(tree->fallAngle * fallDir, 0, 0, 1);
    }
    
    /* Sway animation */
    if (tree->alive || tree->isLastTree) {
        float sway = sinf(gTime * 1.5f + tree->swayPhase) * tree->swayAmount;
        glRotatef(sway, 0, 0, 1);
        glRotatef(sway * 0.5f, 1, 0, 0);
    }
    
    if (tree->regrowing) {
        glScalef(scale, scale, scale);
    }
    
    /* Trunk */
    float trunkMat[4] = {tree->trunkColor[0], tree->trunkColor[1],
                         tree->trunkColor[2], 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, trunkMat);
    glMaterialfv(GL_FRONT, GL_AMBIENT, trunkMat);
    drawCylinder(tree->radius, tree->height * 0.6f, 8);
    
    /* Foliage: layered cones */
    glPushMatrix();
    glTranslatef(0, tree->height * 0.35f, 0);
    
    float leafMat[4] = {tree->leafColor[0], tree->leafColor[1],
                        tree->leafColor[2], 1.0f};
    float leafAmb[4] = {tree->leafColor[0]*0.5f, tree->leafColor[1]*0.6f,
                        tree->leafColor[2]*0.3f, 1.0f};
    /* No specular highlights — prevents yellow sheen */
    float leafSpec[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    /* Slight green self-emission — keeps leaves green under any light */
    float leafEmit[4] = {0.0f, 0.06f, 0.0f, 1.0f};
    
    /* If glowing, brighten leaves with stronger green emission */
    if (tree->glowIntensity > 0.0f) {
        float g = tree->glowIntensity;
        leafMat[0] += g * 0.05f;
        leafMat[1] += g * 0.35f;
        leafMat[2] += g * 0.02f;
        leafEmit[1] = 0.06f + g * 0.15f;
    }
    
    glMaterialfv(GL_FRONT, GL_DIFFUSE, leafMat);
    glMaterialfv(GL_FRONT, GL_AMBIENT, leafAmb);
    glMaterialfv(GL_FRONT, GL_SPECULAR, leafSpec);
    glMaterialfv(GL_FRONT, GL_EMISSION, leafEmit);
    
    /* Bottom cone */
    drawCone(tree->height * 0.35f, tree->height * 0.35f, 12);
    
    /* Middle cone */
    glTranslatef(0, tree->height * 0.2f, 0);
    drawCone(tree->height * 0.28f, tree->height * 0.3f, 12);
    
    /* Top cone */
    glTranslatef(0, tree->height * 0.15f, 0);
    drawCone(tree->height * 0.2f, tree->height * 0.25f, 12);
    
    /* Glow effect AFTER cones — subtle halos around the tree (not a sphere) */
    if (tree->isLastTree && tree->glowIntensity > 0.0f) {
        glDisable(GL_LIGHTING);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        float pulse = 0.7f + 0.3f * sinf(gTime * 2.0f);
        float gi = tree->glowIntensity * pulse;
        
        /* Small glow ring at bottom foliage */
        glPushMatrix();
        glTranslatef(0, -tree->height * 0.35f, 0);
        glColor4f(0.1f, 0.9f, 0.15f, gi * 0.12f);
        drawDisk(tree->height * 0.3f, tree->height * 0.55f, 16);
        glPopMatrix();
        
        /* Subtle glow halo at mid foliage */
        glPushMatrix();
        glTranslatef(0, -tree->height * 0.15f, 0);
        glColor4f(0.15f, 0.95f, 0.2f, gi * 0.1f);
        drawDisk(tree->height * 0.2f, tree->height * 0.42f, 16);
        glPopMatrix();
        
        /* Tiny glow at treetop */
        glColor4f(0.2f, 1.0f, 0.25f, gi * 0.15f);
        drawSphere(tree->height * 0.08f, 8, 6);
        
        /* Vertical light pillar (subtle spotlight column) */
        glColor4f(0.1f, 0.85f, 0.15f, gi * 0.06f);
        glPushMatrix();
        glTranslatef(0, -tree->height * 0.45f, 0);
        drawCylinder(tree->height * 0.12f, tree->height * 0.8f, 10);
        glPopMatrix();
        
        glDisable(GL_BLEND);
        glEnable(GL_LIGHTING);
    }
    
    /* Reset emission so other objects are not tinted green */
    {
        float noEmit[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        glMaterialfv(GL_FRONT, GL_EMISSION, noEmit);
    }
    
    glPopMatrix();
    glPopMatrix();
}

static void drawAllTrees(void) {
    int i;
    for (i = 0; i < gNumTrees; i++) {
        drawTree(&gTrees[i]);
    }
}

static void drawBird(Bird* bird) {
    if (!bird->alive) return;
    
    glPushMatrix();
    glTranslatef(bird->pos.x, bird->pos.y, bird->pos.z);
    
    /* Face direction of movement */
    float angle = atan2f(bird->vel.x, bird->vel.z) * 180.0f / PI;
    glRotatef(angle, 0, 1, 0);
    
    float wingAngle = sinf(gTime * 8.0f + bird->wingPhase) * 40.0f;
    float s = bird->size;
    
    float birdMat[4] = {bird->color[0], bird->color[1], bird->color[2], 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, birdMat);
    glMaterialfv(GL_FRONT, GL_AMBIENT, birdMat);
    
    /* Body */
    glPushMatrix();
    glScalef(s * 0.3f, s * 0.2f, s * 0.8f);
    glutSolidSphere(1.0, 8, 6);
    glPopMatrix();
    
    /* Left wing */
    glPushMatrix();
    glRotatef(wingAngle, 0, 0, 1);
    glBegin(GL_TRIANGLES);
    glNormal3f(0, 1, 0);
    glVertex3f(0, 0, -s * 0.2f);
    glVertex3f(-s * 1.2f, s * 0.1f, 0);
    glVertex3f(0, 0, s * 0.2f);
    glEnd();
    glPopMatrix();
    
    /* Right wing */
    glPushMatrix();
    glRotatef(-wingAngle, 0, 0, 1);
    glBegin(GL_TRIANGLES);
    glNormal3f(0, 1, 0);
    glVertex3f(0, 0, -s * 0.2f);
    glVertex3f(s * 1.2f, s * 0.1f, 0);
    glVertex3f(0, 0, s * 0.2f);
    glEnd();
    glPopMatrix();
    
    glPopMatrix();
}

static void drawAllBirds(void) {
    int i;
    for (i = 0; i < gNumBirds; i++) {
        drawBird(&gBirds[i]);
    }
}

static void drawMachine(Machine* m) {
    glPushMatrix();
    glTranslatef(m->pos.x, m->pos.y, m->pos.z);
    
    /* ── Tracks / Treads (two continuous track units) ── */
    float trackMat[4] = {0.08f, 0.08f, 0.08f, 1.0f}; /* near black */
    glMaterialfv(GL_FRONT, GL_DIFFUSE, trackMat);
    glMaterialfv(GL_FRONT, GL_AMBIENT, trackMat);
    /* Left track */
    glPushMatrix();
    glTranslatef(0, 0.25f, m->depth * 0.38f);
    drawCube(m->width * 1.15f, 0.45f, 0.55f);
    /* Track wheels (front & rear) */
    float wheelMat[4] = {0.12f, 0.12f, 0.10f, 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, wheelMat);
    glPushMatrix();
    glTranslatef(-m->width * 0.45f, 0.0f, 0.0f);
    drawSphere(0.28f, 8, 6);
    glPopMatrix();
    glPushMatrix();
    glTranslatef(m->width * 0.45f, 0.0f, 0.0f);
    drawSphere(0.28f, 8, 6);
    glPopMatrix();
    glPushMatrix();
    glTranslatef(0.0f, 0.0f, 0.0f);
    drawSphere(0.22f, 8, 6);
    glPopMatrix();
    glPopMatrix();
    /* Right track */
    glPushMatrix();
    glTranslatef(0, 0.25f, -m->depth * 0.38f);
    glMaterialfv(GL_FRONT, GL_DIFFUSE, trackMat);
    drawCube(m->width * 1.15f, 0.45f, 0.55f);
    glMaterialfv(GL_FRONT, GL_DIFFUSE, wheelMat);
    glPushMatrix();
    glTranslatef(-m->width * 0.45f, 0.0f, 0.0f);
    drawSphere(0.28f, 8, 6);
    glPopMatrix();
    glPushMatrix();
    glTranslatef(m->width * 0.45f, 0.0f, 0.0f);
    drawSphere(0.28f, 8, 6);
    glPopMatrix();
    glPopMatrix();
    
    /* ── Main Body / Chassis ── */
    float bodyMat[4] = {m->color[0], m->color[1], m->color[2], 1.0f};
    float bodyAmb[4] = {m->color[0]*0.4f, m->color[1]*0.4f, m->color[2]*0.4f, 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, bodyMat);
    glMaterialfv(GL_FRONT, GL_AMBIENT, bodyAmb);
    glPushMatrix();
    glTranslatef(0, 0.85f, 0);
    drawCube(m->width * 0.95f, 0.7f, m->depth * 0.75f);
    glPopMatrix();
    
    /* ── Engine Block (rear hump) ── */
    float engineMat[4] = {m->color[0]*0.7f, m->color[1]*0.7f, m->color[2]*0.7f, 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, engineMat);
    glPushMatrix();
    glTranslatef(-m->width * 0.3f, 1.1f, 0);
    drawCube(m->width * 0.35f, 0.5f, m->depth * 0.65f);
    glPopMatrix();
    
    /* ── Exhaust Pipe ── */
    float pipeMat[4] = {0.15f, 0.15f, 0.15f, 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, pipeMat);
    glPushMatrix();
    glTranslatef(-m->width * 0.35f, 1.35f, m->depth * 0.2f);
    drawCylinder(0.06f, 0.6f, 6);
    glPopMatrix();
    
    /* ── Cab / Operator Cabin ── */
    float cabMat[4] = {m->color[0]*0.85f, m->color[1]*0.85f, m->color[2]*0.85f, 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, cabMat);
    glPushMatrix();
    glTranslatef(0, 1.55f, 0);
    drawCube(m->width * 0.38f, 0.75f, m->depth * 0.45f);
    /* Cab window (dark glass) */
    float glassMat[4] = {0.08f, 0.12f, 0.15f, 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, glassMat);
    glPushMatrix();
    glTranslatef(m->width * 0.195f, 0.08f, 0);
    drawCube(0.02f, 0.4f, m->depth * 0.35f);
    glPopMatrix();
    /* Cab roof */
    float roofMat[4] = {0.1f, 0.1f, 0.1f, 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, roofMat);
    glPushMatrix();
    glTranslatef(0, 0.42f, 0);
    drawCube(m->width * 0.42f, 0.06f, m->depth * 0.5f);
    glPopMatrix();
    glPopMatrix();
    
    /* ── Hydraulic Arm (boom + stick) ── */
    float armMat[4] = {0.25f, 0.22f, 0.18f, 1.0f}; /* dark brown-gray */
    glMaterialfv(GL_FRONT, GL_DIFFUSE, armMat);
    glPushMatrix();
    glTranslatef(m->width * 0.5f, 0.9f, 0);
    /* Boom (main arm) — animated chop */
    float chop = sinf(gTime * 3.0f) * 12.0f;
    glRotatef(-25.0f + chop * 0.5f, 0, 0, 1);
    drawCube(1.2f, 0.18f, 0.25f);
    /* Hydraulic cylinder on boom */
    float cylMat[4] = {0.3f, 0.3f, 0.28f, 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, cylMat);
    glPushMatrix();
    glTranslatef(0.0f, 0.15f, 0);
    drawCylinder(0.05f, 0.9f, 6);
    glPopMatrix();
    /* Stick (extends from boom) */
    glMaterialfv(GL_FRONT, GL_DIFFUSE, armMat);
    glPushMatrix();
    glTranslatef(1.1f, 0.0f, 0);
    glRotatef(chop, 0, 0, 1);
    drawCube(0.9f, 0.14f, 0.2f);
    /* Bucket / Blade at the end */
    float bladeMat[4] = {0.2f, 0.2f, 0.2f, 1.0f}; /* steel gray */
    glMaterialfv(GL_FRONT, GL_DIFFUSE, bladeMat);
    glPushMatrix();
    glTranslatef(0.55f, -0.1f, 0);
    glRotatef(15.0f + chop * 0.3f, 0, 0, 1);
    /* Bucket scoop shape */
    drawCube(0.35f, 0.35f, 0.5f);
    /* Bucket teeth */
    float teethMat[4] = {0.5f, 0.5f, 0.45f, 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, teethMat);
    int t;
    for (t = 0; t < 4; t++) {
        glPushMatrix();
        glTranslatef(0.2f, -0.2f, -0.18f + t * 0.12f);
        drawCube(0.04f, 0.1f, 0.04f);
        glPopMatrix();
    }
    glPopMatrix();
    glPopMatrix();
    glPopMatrix();
    
    /* ── Front Blade / Dozer Blade ── */
    float dozerMat[4] = {0.2f, 0.18f, 0.15f, 1.0f}; /* dark steel */
    glMaterialfv(GL_FRONT, GL_DIFFUSE, dozerMat);
    glPushMatrix();
    glTranslatef(m->width * 0.6f, 0.5f, 0);
    drawCube(0.15f, 0.7f, m->depth * 0.85f);
    /* Blade edge */
    float edgeMat[4] = {0.35f, 0.32f, 0.28f, 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, edgeMat);
    glPushMatrix();
    glTranslatef(0.1f, -0.3f, 0);
    drawCube(0.08f, 0.12f, m->depth * 0.88f);
    glPopMatrix();
    glPopMatrix();
    
    /* ── Exhaust Smoke ── */
    if (gCurrentScene == 2) {
        if (randf() < 0.2f) {
            spawnSmoke(m->pos.x - m->width * 0.35f,
                       m->pos.y + 2.2f, m->pos.z + m->depth * 0.2f);
        }
    }
    
    glPopMatrix();
}

static void drawAllMachines(void) {
    if (gCurrentScene < 2 || gCurrentScene > 3) return;
    int i;
    for (i = 0; i < gNumMachines; i++) {
        drawMachine(&gMachines[i]);
    }
}

static void drawBuilding(Building* b) {
    if (!b->active || b->currentHeight < 0.1f) return;
    
    glPushMatrix();
    glTranslatef(b->pos.x, b->currentHeight * 0.5f, b->pos.z);
    
    /* Main structure */
    float bMat[4] = {b->color[0], b->color[1], b->color[2], 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, bMat);
    glMaterialfv(GL_FRONT, GL_AMBIENT, bMat);
    drawCube(b->width, b->currentHeight, b->depth);
    
    /* Windows */
    if (b->hasWindows && b->currentHeight > 2.0f) {
        glDisable(GL_LIGHTING);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        
        float winColor = (gCurrentScene >= 4) ? 0.15f : 0.0f;
        float winBright = (gCurrentScene >= 4) ?
            (0.3f + 0.1f * sinf(gTime * 0.5f)) : 0.8f;
        
        int floors = (int)(b->currentHeight / 1.5f);
        int cols = (int)(b->width / 1.0f);
        if (floors > 8) floors = 8;
        if (cols > 3) cols = 3;
        
        int fy, cx;
        for (fy = 0; fy < floors; fy++) {
            for (cx = 0; cx < cols; cx++) {
                float wx = -b->width * 0.3f + cx * (b->width * 0.6f / cols);
                float wy = -b->currentHeight * 0.4f + fy *
                    (b->currentHeight * 0.8f / floors);
                
                /* Check if window is "lit" */
                int lit = ((fy + cx + (int)(b->pos.x * 10)) % 3 != 0);
                if (lit) {
                    glColor4f(winBright, winBright * 0.9f, winColor,
                              0.8f);
                } else {
                    glColor4f(0.1f, 0.1f, 0.12f, 0.5f);
                }
                
                glPushMatrix();
                glTranslatef(wx, wy, b->depth * 0.51f);
                drawCube(0.35f, 0.5f, 0.02f);
                glPopMatrix();
            }
        }
        
        glDisable(GL_BLEND);
        glEnable(GL_LIGHTING);
    }
    
    /* Rooftop detail */
    float roofMat[4] = {b->color[0] * 0.7f, b->color[1] * 0.7f,
                        b->color[2] * 0.7f, 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, roofMat);
    glPushMatrix();
    glTranslatef(0, b->currentHeight * 0.52f, 0);
    drawCube(b->width * 0.3f, 0.5f, b->depth * 0.3f);
    glPopMatrix();
    
    glPopMatrix();
}

static void drawAllBuildings(void) {
    int i;
    for (i = 0; i < gNumBuildings; i++) {
        drawBuilding(&gBuildings[i]);
    }
}

/* ── Draw Child (Scene 5) ──────────────────────────────────────────────────── */

static void drawChild(float x, float z) {
    if (!gChildVisible) return;
    
    glPushMatrix();
    glTranslatef(x, 0.0f, z);
    
    float walkBob = sinf(gTime * 4.0f) * 0.1f;
    glTranslatef(0, walkBob, 0);
    
    /* Legs */
    float legMat[4] = {0.2f, 0.3f, 0.6f, 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, legMat);
    glPushMatrix();
    glTranslatef(-0.1f, 0.35f, 0);
    float legSwing = sinf(gTime * 4.0f) * 15.0f;
    glRotatef(legSwing, 1, 0, 0);
    drawCube(0.12f, 0.5f, 0.12f);
    glPopMatrix();
    glPushMatrix();
    glTranslatef(0.1f, 0.35f, 0);
    glRotatef(-legSwing, 1, 0, 0);
    drawCube(0.12f, 0.5f, 0.12f);
    glPopMatrix();
    
    /* Body */
    float bodyMat[4] = {0.8f, 0.3f, 0.2f, 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, bodyMat);
    glPushMatrix();
    glTranslatef(0, 0.8f, 0);
    drawCube(0.3f, 0.45f, 0.2f);
    glPopMatrix();
    
    /* Head */
    float headMat[4] = {0.9f, 0.7f, 0.55f, 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, headMat);
    glPushMatrix();
    glTranslatef(0, 1.2f, 0);
    drawSphere(0.18f, 8, 6);
    glPopMatrix();
    
    /* Arms */
    float armMat[4] = {0.9f, 0.7f, 0.55f, 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, armMat);
    glPushMatrix();
    glTranslatef(-0.25f, 0.85f, 0);
    float armSwing = sinf(gTime * 4.0f) * 20.0f;
    glRotatef(-armSwing + 20.0f, 1, 0, 0);
    drawCube(0.08f, 0.35f, 0.08f);
    glPopMatrix();
    glPushMatrix();
    glTranslatef(0.25f, 0.85f, 0);
    glRotatef(armSwing + 20.0f, 1, 0, 0);
    drawCube(0.08f, 0.35f, 0.08f);
    glPopMatrix();
    
    /* Small sapling the child carries / plants */
    if (gSceneTime > 15.0f) {
        float plantProgress = smoothstep(15.0f, 25.0f, gSceneTime);
        float saplingY = lerpf(0.7f, 0.0f, plantProgress);
        
        float sapTrunk[4] = {0.4f, 0.25f, 0.1f, 1.0f};
        glMaterialfv(GL_FRONT, GL_DIFFUSE, sapTrunk);
        glPushMatrix();
        glTranslatef(0.3f, saplingY, 0.2f);
        drawCylinder(0.03f, 0.4f, 6);
        
        float sapLeaf[4] = {0.2f, 0.7f, 0.15f, 1.0f};
        glMaterialfv(GL_FRONT, GL_DIFFUSE, sapLeaf);
        glTranslatef(0, 0.3f, 0);
        drawCone(0.15f, 0.25f, 6);
        glPopMatrix();
    }
    
    glPopMatrix();
}

/* ── Draw Mountains (Background) ───────────────────────────────────────────── */

static void drawMountains(void) {
    float mtColor;
    if (gCurrentScene >= 3 && gCurrentScene <= 4) {
        mtColor = 0.3f;
    } else {
        mtColor = 0.4f;
    }
    
    float matDiff[4] = {mtColor * 0.6f, mtColor * 0.7f, mtColor, 1.0f};
    float matAmb[4]  = {mtColor * 0.3f, mtColor * 0.35f, mtColor * 0.5f, 1.0f};
    glMaterialfv(GL_FRONT, GL_DIFFUSE, matDiff);
    glMaterialfv(GL_FRONT, GL_AMBIENT, matAmb);
    
    /* Series of triangular mountains */
    int i;
    float mountainData[][3] = {
        {-20, 8,  -35}, {-12, 10, -38}, {-4, 7,  -33},
        { 5,  11, -37}, { 14, 8,  -34}, {22, 9,  -36},
        {-16, 6,  -30}, { 0,  5,  -28}, {10, 6,  -31}
    };
    int numMts = 9;
    
    for (i = 0; i < numMts; i++) {
        glPushMatrix();
        glTranslatef(mountainData[i][0], 0, mountainData[i][2]);
        float h = mountainData[i][1];
        
        glBegin(GL_TRIANGLES);
        glNormal3f(0, 0.5f, 0.5f);
        glVertex3f(-5.0f, 0, 3.0f);
        glVertex3f(0, h, 0);
        glVertex3f(5.0f, 0, 3.0f);
        
        glNormal3f(0.5f, 0.5f, 0);
        glVertex3f(5.0f, 0, 3.0f);
        glVertex3f(0, h, 0);
        glVertex3f(5.0f, 0, -3.0f);
        
        glNormal3f(0, 0.5f, -0.5f);
        glVertex3f(5.0f, 0, -3.0f);
        glVertex3f(0, h, 0);
        glVertex3f(-5.0f, 0, -3.0f);
        
        glNormal3f(-0.5f, 0.5f, 0);
        glVertex3f(-5.0f, 0, -3.0f);
        glVertex3f(0, h, 0);
        glVertex3f(-5.0f, 0, 3.0f);
        glEnd();
        
        /* Snow cap */
        if (h > 7.0f && gCurrentScene <= 2) {
            float snowMat[4] = {0.95f, 0.95f, 0.97f, 1.0f};
            glMaterialfv(GL_FRONT, GL_DIFFUSE, snowMat);
            glMaterialfv(GL_FRONT, GL_AMBIENT, snowMat);
            glPushMatrix();
            glTranslatef(0, h * 0.7f, 0);
            drawCone(1.5f, h * 0.35f, 6);
            glPopMatrix();
            glMaterialfv(GL_FRONT, GL_DIFFUSE, matDiff);
            glMaterialfv(GL_FRONT, GL_AMBIENT, matAmb);
        }
        
        glPopMatrix();
    }
}

/* ── Grass Patches (Scenes 1, 5) ──────────────────────────────────────────── */

static void drawGrassPatches(float density) {
    if (density < 0.01f) return;
    
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    int i;
    srand(42); /* deterministic grass placement */
    for (i = 0; i < (int)(MAX_GRASS * density); i++) {
        float gx = randfRange(-20.0f, 20.0f);
        float gz = randfRange(-25.0f, 5.0f);
        float gh = randfRange(0.2f, 0.6f) * density;
        float sway = sinf(gTime * 2.5f + gx * 0.5f + gz * 0.3f) * 5.0f;
        
        glPushMatrix();
        glTranslatef(gx, 0, gz);
        glRotatef(sway, 0, 0, 1);
        
        glColor4f(0.15f + randf() * 0.1f, 0.5f + randf() * 0.3f,
                  0.1f, 0.8f * density);
        
        glBegin(GL_TRIANGLES);
        glVertex3f(-0.05f, 0, 0);
        glVertex3f(0.05f, 0, 0);
        glVertex3f(0, gh, 0);
        
        glVertex3f(0, 0, -0.05f);
        glVertex3f(0, 0, 0.05f);
        glVertex3f(0.02f, gh * 0.8f, 0);
        glEnd();
        
        glPopMatrix();
    }
    srand((unsigned)time(NULL)); /* restore randomness */
    
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

/* ── Flowers (Scene 1, 5) ─────────────────────────────────────────────────── */

static void drawFlowers(float density) {
    if (density < 0.01f) return;
    
    int i;
    srand(99);
    glDisable(GL_LIGHTING);
    
    for (i = 0; i < (int)(20 * density); i++) {
        float fx = randfRange(-18.0f, 18.0f);
        float fz = randfRange(-20.0f, 3.0f);
        float fh = 0.3f;
        float petalR = randf();
        float petalG = randf();
        float petalB = randf();
        
        glPushMatrix();
        glTranslatef(fx, 0, fz);
        
        /* Stem */
        glColor3f(0.2f, 0.6f, 0.15f);
        glBegin(GL_LINES);
        glVertex3f(0, 0, 0);
        glVertex3f(0, fh, 0);
        glEnd();
        
        /* Petals */
        glTranslatef(0, fh, 0);
        glColor3f(petalR, petalG, petalB);
        int p;
        for (p = 0; p < 5; p++) {
            float a = p * 72.0f + gTime * 10.0f;
            float px = cosf(a * PI / 180.0f) * 0.08f;
            float pz = sinf(a * PI / 180.0f) * 0.08f;
            glPushMatrix();
            glTranslatef(px, 0, pz);
            glutSolidSphere(0.04, 4, 4);
            glPopMatrix();
        }
        /* Center */
        glColor3f(1.0f, 0.9f, 0.2f);
        glutSolidSphere(0.035, 4, 4);
        
        glPopMatrix();
    }
    srand((unsigned)time(NULL));
    glEnable(GL_LIGHTING);
}

/* ── Scene Update Logic ────────────────────────────────────────────────────── */

static void updateScene1(float dt) {
    /* "A Living World" — sunny, birds flying, trees swaying */
    
    gTargetSkyTop[0] = 0.25f; gTargetSkyTop[1] = 0.45f; gTargetSkyTop[2] = 0.85f;
    gTargetSkyBot[0] = 0.55f; gTargetSkyBot[1] = 0.75f; gTargetSkyBot[2] = 0.95f;
    gTargetGroundColor[0] = 0.18f;
    gTargetGroundColor[1] = 0.52f;
    gTargetGroundColor[2] = 0.12f;
    
    /* Sun position: slowly arc */
    gSunPos[0] = -15.0f + gSceneTime * 0.15f;
    gSunPos[1] = 15.0f + sinf(gSceneTime * 0.05f) * 3.0f;
    gSunPos[2] = -25.0f;
    
    gRiverAlpha = 1.0f;
    gRiverFlow += dt;
    
    /* All trees alive */
    int i;
    for (i = 0; i < gNumTrees; i++) {
        gTrees[i].alive = 1;
        gTrees[i].fallAngle = 0;
    }
    
    /* All birds alive, flying in arcs */
    for (i = 0; i < gNumBirds; i++) {
        gBirds[i].alive = 1;
        gBirds[i].pos.x += gBirds[i].vel.x * dt;
        gBirds[i].pos.y += sinf(gTime * 1.5f + i) * dt * 0.5f;
        gBirds[i].pos.z += gBirds[i].vel.z * dt;
        
        /* Wrap around */
        if (gBirds[i].pos.x > 20) { gBirds[i].pos.x = -20; }
        if (gBirds[i].pos.x < -20) { gBirds[i].pos.x = 20; }
        if (gBirds[i].pos.z > 5) { gBirds[i].pos.z = -20; }
        if (gBirds[i].pos.z < -25) { gBirds[i].pos.z = 5; }
    }
    
    /* Occasional leaf particles */
    if (randf() < 0.05f) {
        int ti = rand() % gNumTrees;
        spawnLeaf(gTrees[ti].pos.x,
                  gTrees[ti].height * 0.7f,
                  gTrees[ti].pos.z);
    }
    
    /* Camera: wide angle, gentle pan */
    gCamera.eyeTarget.x = sinf(gSceneTime * 0.08f) * 3.0f;
    gCamera.eyeTarget.y = 5.0f + sinf(gSceneTime * 0.05f) * 0.5f;
    gCamera.eyeTarget.z = 14.0f;
    gCamera.lookTarget.x = sinf(gSceneTime * 0.05f) * 2.0f;
    gCamera.lookTarget.y = 3.0f;
    gCamera.lookTarget.z = -10.0f;
    gCamera.targetFov = 65.0f;
    
    /* Narration */
    if (gSceneTime < 6.0f) {
        gNarrationText = "Once, the Earth was full of life...";
        gNarrationAlpha = smoothstep(0.0f, 3.0f, gSceneTime) *
                          (1.0f - smoothstep(4.0f, 6.0f, gSceneTime));
    } else if (gSceneTime > 15.0f && gSceneTime < 25.0f) {
        gNarrationText = "Forests stretched across the land, teeming with harmony.";
        gNarrationAlpha = smoothstep(15.0f, 18.0f, gSceneTime) *
                          (1.0f - smoothstep(22.0f, 25.0f, gSceneTime));
    } else {
        gNarrationAlpha *= 0.95f;
    }
    
    /* Scene title */
    if (gSceneTime < 5.0f) {
        gMoralAlpha = smoothstep(1.0f, 3.0f, gSceneTime) *
                      (1.0f - smoothstep(3.5f, 5.0f, gSceneTime));
    }
    
    /* Neutral white lighting to keep trees green */
    gAmbientLight[0] = 0.25f; gAmbientLight[1] = 0.30f;
    gAmbientLight[2] = 0.28f; gAmbientLight[3] = 1.0f;
}

static void updateScene2(float dt) {
    /* "Destruction Begins" — machines enter, trees fall */
    
    /* Sky slightly darkens */
    float t = gSceneTime / SCENE_DURATION;
    gTargetSkyTop[0] = lerpf(0.25f, 0.35f, t);
    gTargetSkyTop[1] = lerpf(0.45f, 0.4f, t);
    gTargetSkyTop[2] = lerpf(0.85f, 0.6f, t);
    gTargetSkyBot[0] = lerpf(0.55f, 0.5f, t);
    gTargetSkyBot[1] = lerpf(0.75f, 0.6f, t);
    gTargetSkyBot[2] = lerpf(0.95f, 0.65f, t);
    
    /* Ground browns */
    gTargetGroundColor[0] = lerpf(0.18f, 0.4f, t);
    gTargetGroundColor[1] = lerpf(0.52f, 0.3f, t);
    gTargetGroundColor[2] = lerpf(0.12f, 0.15f, t);
    
    gRiverAlpha = lerpf(1.0f, 0.3f, t);
    gRiverFlow += dt;
    
    /* Machines move in from the right */
    int i;
    for (i = 0; i < gNumMachines; i++) {
        float startDelay = i * 8.0f;
        if (gSceneTime > startDelay) {
            gMachines[i].pos.x -= gMachines[i].speed * dt;
            if (gMachines[i].pos.x < -20.0f)
                gMachines[i].pos.x = -20.0f;
        }
    }
    
    /* Trees fall sequentially (not the last tree) */
    int treesPerInterval = 4;
    float fallInterval = SCENE_DURATION / (gNumTrees / (float)treesPerInterval);
    
    for (i = 0; i < gNumTrees; i++) {
        if (gTrees[i].isLastTree) continue;
        
        float triggerTime = (i / treesPerInterval) * fallInterval + 5.0f;
        
        if (gSceneTime > triggerTime && gTrees[i].alive) {
            gTrees[i].alive = 0;
            gTrees[i].fallTime = gSceneTime;
            
            /* Spawn dust */
            int j;
            for (j = 0; j < 5; j++) {
                spawnSmoke(gTrees[i].pos.x, 0.5f, gTrees[i].pos.z);
            }
        }
        
        if (!gTrees[i].alive && gTrees[i].fallAngle < 90.0f) {
            float elapsed = gSceneTime - gTrees[i].fallTime;
            gTrees[i].fallAngle = easeOutBounce(
                (elapsed < 1.5f) ? elapsed / 1.5f : 1.0f) * 90.0f;
        }
    }
    
    /* Birds start to flee */
    for (i = 0; i < gNumBirds; i++) {
        if (gSceneTime > 10.0f + i * 3.0f) {
            gBirds[i].vel.x = 4.0f;
            gBirds[i].vel.y = 2.0f;
            if (gBirds[i].pos.x > 25.0f || gBirds[i].pos.y > 20.0f) {
                gBirds[i].alive = 0;
            }
        }
        if (gBirds[i].alive) {
            gBirds[i].pos.x += gBirds[i].vel.x * dt;
            gBirds[i].pos.y += gBirds[i].vel.y * dt;
            gBirds[i].pos.z += gBirds[i].vel.z * dt;
        }
    }
    
    /* Camera: moving, chaotic zoom */
    gCamera.eyeTarget.x = sinf(gSceneTime * 0.2f) * 5.0f;
    gCamera.eyeTarget.y = 4.0f + sinf(gSceneTime * 0.15f) * 1.5f;
    gCamera.eyeTarget.z = 12.0f - t * 3.0f;
    gCamera.lookTarget.x = sinf(gSceneTime * 0.15f) * 3.0f;
    gCamera.lookTarget.y = 2.5f;
    gCamera.lookTarget.z = -10.0f;
    gCamera.targetFov = 60.0f;
    gCamera.shakeAmount = t * 0.3f;
    
    /* Sun moving/dimming */
    gSunPos[0] = 5.0f + gSceneTime * 0.1f;
    gSunPos[1] = 14.0f - t * 3.0f;
    gSunPos[2] = -25.0f;
    
    /* Lighting dims — keep neutral to preserve green */
    gAmbientLight[0] = lerpf(0.25f, 0.20f, t);
    gAmbientLight[1] = lerpf(0.30f, 0.22f, t);
    gAmbientLight[2] = lerpf(0.28f, 0.20f, t);
    gAmbientLight[3] = 1.0f;
    
    /* Narration */
    if (gSceneTime < 8.0f) {
        gNarrationText = "But progress came at a cost...";
        gNarrationAlpha = smoothstep(1.0f, 3.0f, gSceneTime) *
                          (1.0f - smoothstep(6.0f, 8.0f, gSceneTime));
    } else if (gSceneTime > 30.0f && gSceneTime < 42.0f) {
        gNarrationText = "One by one, the trees fell silent.";
        gNarrationAlpha = smoothstep(30.0f, 33.0f, gSceneTime) *
                          (1.0f - smoothstep(39.0f, 42.0f, gSceneTime));
    } else {
        gNarrationAlpha *= 0.95f;
    }
}

static void updateScene3(float dt) {
    /* "Collapse" — buildings rise, all gray */
    float t = gSceneTime / SCENE_DURATION;
    
    /* Gray sky */
    gTargetSkyTop[0] = 0.35f; gTargetSkyTop[1] = 0.35f; gTargetSkyTop[2] = 0.38f;
    gTargetSkyBot[0] = 0.45f; gTargetSkyBot[1] = 0.42f; gTargetSkyBot[2] = 0.42f;
    
    /* Brown/gray ground */
    gTargetGroundColor[0] = 0.35f;
    gTargetGroundColor[1] = 0.28f;
    gTargetGroundColor[2] = 0.2f;
    
    gRiverAlpha = lerpf(0.3f, 0.0f, t);
    
    /* All non-last trees fully fallen */
    int i;
    for (i = 0; i < gNumTrees; i++) {
        if (!gTrees[i].isLastTree) {
            gTrees[i].alive = 0;
            gTrees[i].fallAngle = 90.0f;
        }
    }
    
    /* All birds gone */
    for (i = 0; i < gNumBirds; i++) {
        gBirds[i].alive = 0;
    }
    
    /* Buildings rise sequentially */
    for (i = 0; i < gNumBuildings; i++) {
        float startTime = i * (SCENE_DURATION * 0.6f / gNumBuildings);
        if (gSceneTime > startTime && !gBuildings[i].active) {
            gBuildings[i].active = 1;
            gBuildings[i].riseTime = gSceneTime;
        }
        if (gBuildings[i].active) {
            float elapsed = gSceneTime - gBuildings[i].riseTime;
            float progress = easeInOut(
                (elapsed < 8.0f) ? elapsed / 8.0f : 1.0f);
            gBuildings[i].currentHeight =
                gBuildings[i].targetHeight * progress;
        }
    }
    
    /* Smoke from buildings */
    if (randf() < 0.1f * t) {
        int bi = rand() % gNumBuildings;
        if (gBuildings[bi].active) {
            spawnSmoke(gBuildings[bi].pos.x,
                       gBuildings[bi].currentHeight + 1.0f,
                       gBuildings[bi].pos.z);
        }
    }
    
    /* Machines slowly leave or stop */
    for (i = 0; i < gNumMachines; i++) {
        if (gSceneTime > 20.0f) {
            gMachines[i].pos.x -= gMachines[i].speed * dt * 0.3f;
        }
    }
    
    /* Camera: static with slow zoom (emptiness) */
    gCamera.eyeTarget.x = 0.0f;
    gCamera.eyeTarget.y = 6.0f;
    gCamera.eyeTarget.z = 18.0f - t * 5.0f;
    gCamera.lookTarget.x = 0.0f;
    gCamera.lookTarget.y = 4.0f;
    gCamera.lookTarget.z = -12.0f;
    gCamera.targetFov = 55.0f;
    gCamera.shakeAmount *= 0.95f;
    
    /* Sun barely visible */
    gSunPos[0] = 10.0f;
    gSunPos[1] = 10.0f;
    gSunPos[2] = -25.0f;
    
    /* Dim lighting */
    gAmbientLight[0] = 0.2f; gAmbientLight[1] = 0.18f;
    gAmbientLight[2] = 0.18f; gAmbientLight[3] = 1.0f;
    
    /* Narration */
    if (gSceneTime < 10.0f) {
        gNarrationText = "Where forests stood, concrete rose.";
        gNarrationAlpha = smoothstep(1.0f, 4.0f, gSceneTime) *
                          (1.0f - smoothstep(7.0f, 10.0f, gSceneTime));
    } else if (gSceneTime > 35.0f && gSceneTime < 48.0f) {
        gNarrationText = "The sky forgot the color blue.";
        gNarrationAlpha = smoothstep(35.0f, 38.0f, gSceneTime) *
                          (1.0f - smoothstep(44.0f, 48.0f, gSceneTime));
    } else {
        gNarrationAlpha *= 0.95f;
    }
}

static void updateScene4(float dt) {
    /* "The Last Tree" — emotional, spotlight, leaves falling */
    float t = gSceneTime / SCENE_DURATION;
    
    /* Dark sky with hint of hope */
    gTargetSkyTop[0] = 0.12f; gTargetSkyTop[1] = 0.1f; gTargetSkyTop[2] = 0.2f;
    gTargetSkyBot[0] = 0.2f;  gTargetSkyBot[1] = 0.18f; gTargetSkyBot[2] = 0.22f;
    
    /* Cracked ground */
    gTargetGroundColor[0] = 0.3f;
    gTargetGroundColor[1] = 0.22f;
    gTargetGroundColor[2] = 0.15f;
    
    gRiverAlpha = 0.0f;
    
    /* Only the last tree alive, glowing */
    int i;
    for (i = 0; i < gNumTrees; i++) {
        if (gTrees[i].isLastTree) {
            gTrees[i].alive = 1;
            gTrees[i].glowIntensity = 0.5f + 0.5f * sinf(gTime * 1.5f);
            gTrees[i].swayAmount = 3.0f;
        } else {
            gTrees[i].alive = 0;
            gTrees[i].fallAngle = 90.0f;
        }
    }
    
    /* Leaves falling from the last tree */
    if (randf() < 0.08f) {
        spawnLeaf(gTrees[12].pos.x,
                  gTrees[12].height * 0.6f,
                  gTrees[12].pos.z);
    }
    
    /* Sparkle particles around the tree */
    if (randf() < 0.06f) {
        spawnSparkle(gTrees[12].pos.x,
                     gTrees[12].height * 0.3f,
                     gTrees[12].pos.z);
    }
    
    /* Camera: close-up on the tree, slow orbit */
    float orbit = gSceneTime * 0.04f;
    float camDist = 8.0f;
    gCamera.eyeTarget.x = sinf(orbit) * camDist;
    gCamera.eyeTarget.y = 3.0f + sinf(gSceneTime * 0.08f) * 0.5f;
    gCamera.eyeTarget.z = gTrees[12].pos.z + cosf(orbit) * camDist;
    gCamera.lookTarget.x = gTrees[12].pos.x;
    gCamera.lookTarget.y = gTrees[12].height * 0.4f;
    gCamera.lookTarget.z = gTrees[12].pos.z;
    gCamera.targetFov = 45.0f;
    gCamera.shakeAmount = 0.0f;
    
    /* Very dim ambient, spot-like lighting */
    gAmbientLight[0] = 0.1f; gAmbientLight[1] = 0.08f;
    gAmbientLight[2] = 0.12f; gAmbientLight[3] = 1.0f;
    
    gSunPos[0] = gTrees[12].pos.x;
    gSunPos[1] = 20.0f;
    gSunPos[2] = gTrees[12].pos.z;
    
    /* Narration */
    if (gSceneTime < 10.0f) {
        gNarrationText = "Until only one remained...";
        gNarrationAlpha = smoothstep(1.0f, 4.0f, gSceneTime) *
                          (1.0f - smoothstep(7.0f, 10.0f, gSceneTime));
    } else if (gSceneTime > 20.0f && gSceneTime < 35.0f) {
        gNarrationText = "A single beacon of hope in a dying world.";
        gNarrationAlpha = smoothstep(20.0f, 24.0f, gSceneTime) *
                          (1.0f - smoothstep(31.0f, 35.0f, gSceneTime));
    } else if (gSceneTime > 45.0f) {
        gNarrationText = "But hope... is never truly lost.";
        gNarrationAlpha = smoothstep(45.0f, 48.0f, gSceneTime) *
                          (1.0f - smoothstep(55.0f, 58.0f, gSceneTime));
    } else {
        gNarrationAlpha *= 0.95f;
    }
}

static void updateScene5(float dt) {
    /* "Hope & Restoration" — child plants, rain, regrowth */
    float t = gSceneTime / SCENE_DURATION;
    
    /* Sky gradually clears to blue */
    gTargetSkyTop[0] = lerpf(0.12f, 0.2f, t);
    gTargetSkyTop[1] = lerpf(0.1f, 0.4f, t);
    gTargetSkyTop[2] = lerpf(0.2f, 0.85f, t);
    gTargetSkyBot[0] = lerpf(0.2f, 0.5f, t);
    gTargetSkyBot[1] = lerpf(0.18f, 0.7f, t);
    gTargetSkyBot[2] = lerpf(0.22f, 0.95f, t);
    
    /* Ground re-greens */
    gTargetGroundColor[0] = lerpf(0.3f, 0.15f, t);
    gTargetGroundColor[1] = lerpf(0.22f, 0.5f, t);
    gTargetGroundColor[2] = lerpf(0.15f, 0.1f, t);
    
    gRegrowthProgress = t;
    
    /* Child walks in from the right */
    if (gSceneTime > 5.0f) {
        gChildVisible = 1;
        float walkT = smoothstep(5.0f, 20.0f, gSceneTime);
        gChildX = lerpf(12.0f, gTrees[12].pos.x + 1.5f, walkT);
    }
    
    /* Rain starts around time 25 */
    if (gSceneTime > 25.0f && gSceneTime < 45.0f) {
        if (randf() < 0.4f) {
            spawnRain(randfRange(-15.0f, 15.0f),
                      randfRange(-20.0f, 5.0f));
        }
    }
    
    /* Trees regrow after rain */
    int i;
    float regrowStart = 30.0f;
    for (i = 0; i < gNumTrees; i++) {
        if (gTrees[i].isLastTree) {
            gTrees[i].alive = 1;
            gTrees[i].glowIntensity = lerpf(0.5f, 0.0f, t);
            continue;
        }
        float delay = regrowStart + (i * 1.2f);
        if (gSceneTime > delay) {
            gTrees[i].regrowing = 1;
            float rT = smoothstep(delay, delay + 8.0f, gSceneTime);
            gTrees[i].regrowScale = rT;
            gTrees[i].alive = 1;
            gTrees[i].fallAngle = 0.0f;
        }
    }
    
    /* Birds return */
    if (gSceneTime > 40.0f) {
        for (i = 0; i < gNumBirds; i++) {
            gBirds[i].alive = 1;
            float delay2 = 40.0f + i * 2.0f;
            if (gSceneTime > delay2) {
                float bT = smoothstep(delay2, delay2 + 5.0f, gSceneTime);
                gBirds[i].pos.x = lerpf(-25.0f,
                    randfRange(-10.0f, 10.0f), bT);
                gBirds[i].pos.y = lerpf(15.0f,
                    randfRange(6.0f, 10.0f), bT);
                gBirds[i].pos.z = randfRange(-15.0f, 0.0f);
                gBirds[i].vel.x = randfRange(-1.0f, 1.0f);
                gBirds[i].vel.z = randfRange(-0.5f, 0.5f);
            }
        }
    }
    
    /* River returns */
    gRiverAlpha = smoothstep(35.0f, 50.0f, gSceneTime);
    gRiverFlow += dt;
    
    /* Sparkle particles for regrowth magic */
    if (gSceneTime > 28.0f && randf() < 0.12f) {
        spawnSparkle(randfRange(-10.0f, 10.0f), 0.5f,
                     randfRange(-15.0f, 0.0f));
    }
    
    /* Buildings fade/shrink (optional: they could stay) */
    for (i = 0; i < gNumBuildings; i++) {
        if (gBuildings[i].active && gSceneTime > 40.0f) {
            float shrinkT = smoothstep(40.0f, 55.0f, gSceneTime);
            gBuildings[i].currentHeight =
                gBuildings[i].targetHeight * (1.0f - shrinkT * 0.7f);
        }
    }
    
    /* Camera: pull back to reveal the restored world */
    gCamera.eyeTarget.x = sinf(gSceneTime * 0.03f) * 2.0f;
    gCamera.eyeTarget.y = lerpf(3.0f, 8.0f, t);
    gCamera.eyeTarget.z = lerpf(8.0f, 20.0f, t);
    gCamera.lookTarget.x = 0.0f;
    gCamera.lookTarget.y = lerpf(2.0f, 3.5f, t);
    gCamera.lookTarget.z = -10.0f;
    gCamera.targetFov = lerpf(50.0f, 70.0f, t);
    
    /* Sun returns! */
    gSunPos[0] = -10.0f + gSceneTime * 0.2f;
    gSunPos[1] = lerpf(5.0f, 16.0f, t);
    gSunPos[2] = -25.0f;
    
    /* Neutral lighting returns — preserves green trees */
    gAmbientLight[0] = lerpf(0.1f, 0.25f, t);
    gAmbientLight[1] = lerpf(0.08f, 0.30f, t);
    gAmbientLight[2] = lerpf(0.12f, 0.28f, t);
    gAmbientLight[3] = 1.0f;
    
    /* Narration */
    if (gSceneTime < 10.0f) {
        gNarrationText = "And hope depended on us...";
        gNarrationAlpha = smoothstep(1.0f, 4.0f, gSceneTime) *
                          (1.0f - smoothstep(7.0f, 10.0f, gSceneTime));
    } else if (gSceneTime > 20.0f && gSceneTime < 32.0f) {
        gNarrationText = "A single act of kindness can heal a world.";
        gNarrationAlpha = smoothstep(20.0f, 23.0f, gSceneTime) *
                          (1.0f - smoothstep(28.0f, 32.0f, gSceneTime));
    } else {
        gNarrationAlpha *= 0.95f;
    }
    
    /* Final moral */
    if (gSceneTime > 48.0f) {
        gMoralAlpha = smoothstep(48.0f, 52.0f, gSceneTime);
    }
}

/* ── Main Update ───────────────────────────────────────────────────────────── */

static void updateCameraSmooth(float dt) {
    float speed = 1.5f * dt;
    gCamera.eye.x = lerpf(gCamera.eye.x, gCamera.eyeTarget.x, speed);
    gCamera.eye.y = lerpf(gCamera.eye.y, gCamera.eyeTarget.y, speed);
    gCamera.eye.z = lerpf(gCamera.eye.z, gCamera.eyeTarget.z, speed);
    gCamera.target.x = lerpf(gCamera.target.x, gCamera.lookTarget.x, speed);
    gCamera.target.y = lerpf(gCamera.target.y, gCamera.lookTarget.y, speed);
    gCamera.target.z = lerpf(gCamera.target.z, gCamera.lookTarget.z, speed);
    gCamera.fov = lerpf(gCamera.fov, gCamera.targetFov, speed);
    
    /* Camera shake */
    if (gCamera.shakeAmount > 0.01f) {
        gCamera.shakeTime += dt * 20.0f;
        float sx = sinf(gCamera.shakeTime * 7.3f) * gCamera.shakeAmount;
        float sy = cosf(gCamera.shakeTime * 5.7f) * gCamera.shakeAmount;
        gCamera.eye.x += sx;
        gCamera.eye.y += sy;
    }
}

static void updateSkyColors(float dt) {
    float speed = 2.0f * dt;
    lerpVec3(gSkyTop, gSkyTop, gTargetSkyTop, speed);
    lerpVec3(gSkyBot, gSkyBot, gTargetSkyBot, speed);
    lerpVec3(gGroundColor, gGroundColor, gTargetGroundColor, speed);
}

static void updateCloudPositions(float dt) {
    int i;
    for (i = 0; i < MAX_CLOUDS; i++) {
        gClouds[i].pos.x += gClouds[i].speed * dt;
        if (gClouds[i].pos.x > 35.0f) gClouds[i].pos.x = -35.0f;
    }
}

static void update(float dt) {
    if (gPaused) return;
    
    dt *= gSpeed;
    gTime += dt;
    gSceneTime += dt;
    
    /* Check scene transitions */
    if (gSceneTime >= SCENE_DURATION && gCurrentScene < 5) {
        gCurrentScene++;
        gSceneTime = 0.0f;
        gFadeAlpha = 1.0f;
        gFading = 1;
    }
    
    /* Fade in/out */
    if (gFading) {
        gFadeAlpha -= dt * 0.8f;
        if (gFadeAlpha <= 0.0f) {
            gFadeAlpha = 0.0f;
            gFading = 0;
        }
    }
    
    /* Fade to black near end of each scene */
    float endFade = SCENE_DURATION - 2.0f;
    if (gSceneTime > endFade && gCurrentScene < 5) {
        gFadeAlpha = smoothstep(endFade, SCENE_DURATION, gSceneTime);
    }
    
    /* End of animation: hold on moral */
    if (gCurrentScene == 5 && gSceneTime >= SCENE_DURATION) {
        gSceneTime = SCENE_DURATION;
        /* Stay on final frame */
    }
    
    /* Update current scene */
    switch (gCurrentScene) {
        case 1: updateScene1(dt); break;
        case 2: updateScene2(dt); break;
        case 3: updateScene3(dt); break;
        case 4: updateScene4(dt); break;
        case 5: updateScene5(dt); break;
    }
    
    updateCameraSmooth(dt);
    updateSkyColors(dt);
    updateParticles(dt);
    updateCloudPositions(dt);
}

/* ── Lighting Setup ────────────────────────────────────────────────────────── */

static void setupLighting(void) {
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT, GL_AMBIENT_AND_DIFFUSE);
    
    /* Main directional light (sun) */
    float light0_pos[4] = {gSunPos[0], gSunPos[1], gSunPos[2], 0.0f};
    float light0_diff[4];
    float light0_amb[4];
    
    if (gCurrentScene <= 2) {
        float warm = 1.0f - (gCurrentScene == 2 ?
                    gSceneTime / SCENE_DURATION * 0.4f : 0.0f);
        light0_diff[0] = 0.75f * warm;
        light0_diff[1] = 0.85f * warm;
        light0_diff[2] = 0.80f * warm;
        light0_diff[3] = 1.0f;
    } else if (gCurrentScene == 3) {
        light0_diff[0] = 0.4f; light0_diff[1] = 0.38f;
        light0_diff[2] = 0.35f; light0_diff[3] = 1.0f;
    } else if (gCurrentScene == 4) {
        light0_diff[0] = 0.15f; light0_diff[1] = 0.12f;
        light0_diff[2] = 0.2f; light0_diff[3] = 1.0f;
    } else {
        float t = gSceneTime / SCENE_DURATION;
        light0_diff[0] = lerpf(0.15f, 0.75f, t);
        light0_diff[1] = lerpf(0.12f, 0.85f, t);
        light0_diff[2] = lerpf(0.2f, 0.78f, t);
        light0_diff[3] = 1.0f;
    }
    
    light0_amb[0] = gAmbientLight[0];
    light0_amb[1] = gAmbientLight[1];
    light0_amb[2] = gAmbientLight[2];
    light0_amb[3] = 1.0f;
    
    glLightfv(GL_LIGHT0, GL_POSITION, light0_pos);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, light0_diff);
    glLightfv(GL_LIGHT0, GL_AMBIENT, light0_amb);
    
    /* Spotlight on the last tree (scene 4) */
    if (gCurrentScene == 4) {
        float spot_pos[4] = {gTrees[12].pos.x, 15.0f,
                            gTrees[12].pos.z, 1.0f};
        float spot_dir[3] = {0.0f, -1.0f, 0.0f};
        float spot_diff[4] = {0.6f, 0.8f, 0.5f, 1.0f};
        
        glLightfv(GL_LIGHT1, GL_POSITION, spot_pos);
        glLightfv(GL_LIGHT1, GL_DIFFUSE, spot_diff);
        glLightfv(GL_LIGHT1, GL_SPOT_DIRECTION, spot_dir);
        glLightf(GL_LIGHT1, GL_SPOT_CUTOFF, 25.0f);
        glLightf(GL_LIGHT1, GL_SPOT_EXPONENT, 15.0f);
    } else {
        float noLight[4] = {0, 0, 0, 1};
        glLightfv(GL_LIGHT1, GL_DIFFUSE, noLight);
    }
}

/* ── HUD / UI Overlay ──────────────────────────────────────────────────────── */

static void drawHUD(void) {
    /* Scene indicator */
    char sceneStr[64];
    sprintf(sceneStr, "Scene %d / 5", gCurrentScene);
    drawText2D(sceneStr, 10, gWindowH - 25, 1, 1, 1, 0.5f,
               GLUT_BITMAP_HELVETICA_12);
    
    /* Time */
    float totalElapsed = (gCurrentScene - 1) * SCENE_DURATION + gSceneTime;
    int mins = (int)(totalElapsed / 60.0f);
    int secs = (int)(totalElapsed) % 60;
    char timeStr[32];
    sprintf(timeStr, "%d:%02d / 5:00", mins, secs);
    drawText2D(timeStr, 10, gWindowH - 42, 1, 1, 1, 0.5f,
               GLUT_BITMAP_HELVETICA_12);
    
    /* Speed indicator */
    if (gSpeed != 1.0f) {
        char speedStr[32];
        sprintf(speedStr, "Speed: %.1fx", gSpeed);
        drawText2D(speedStr, 10, gWindowH - 59, 1, 0.8f, 0.3f, 0.7f,
                   GLUT_BITMAP_HELVETICA_12);
    }
    
    /* Pause indicator */
    if (gPaused) {
        drawCenteredText("|| PAUSED ||", gWindowH / 2 + 30,
                         1, 1, 1, 0.8f, GLUT_BITMAP_TIMES_ROMAN_24);
        drawCenteredText("Press SPACE to resume", gWindowH / 2,
                         0.8f, 0.8f, 0.8f, 0.6f,
                         GLUT_BITMAP_HELVETICA_12);
    }
    
    /* Scene titles */
    const char* sceneTitles[] = {
        "Chapter I: A Living World",
        "Chapter II: The Beginning of Destruction",
        "Chapter III: Collapse",
        "Chapter IV: The Last Tree",
        "Chapter V: Hope & Restoration"
    };
    
    if (gSceneTime < 5.0f) {
        float alpha = smoothstep(0.5f, 2.0f, gSceneTime) *
                      (1.0f - smoothstep(3.5f, 5.0f, gSceneTime));
        drawTitle(sceneTitles[gCurrentScene - 1],
                  gWindowH * 0.75f, 1, 1, 1, alpha);
    }
    
    /* Narration */
    if (gNarrationAlpha > 0.01f) {
        /* Background bar */
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        
        glMatrixMode(GL_PROJECTION);
        glPushMatrix();
        glLoadIdentity();
        gluOrtho2D(0, gWindowW, 0, gWindowH);
        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glLoadIdentity();
        
        glColor4f(0, 0, 0, gNarrationAlpha * 0.4f);
        float barY = gWindowH * 0.12f;
        glBegin(GL_QUADS);
        glVertex2f(0, barY - 20);
        glVertex2f(gWindowW, barY - 20);
        glVertex2f(gWindowW, barY + 25);
        glVertex2f(0, barY + 25);
        glEnd();
        
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
        
        drawCenteredText(gNarrationText, gWindowH * 0.12f,
                         1.0f, 0.95f, 0.8f, gNarrationAlpha,
                         GLUT_BITMAP_TIMES_ROMAN_24);
    }
    
    /* Final moral (Scene 5 end) */
    if (gCurrentScene == 5 && gMoralAlpha > 0.01f) {
        /* Dark overlay */
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        
        glMatrixMode(GL_PROJECTION);
        glPushMatrix();
        glLoadIdentity();
        gluOrtho2D(0, gWindowW, 0, gWindowH);
        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glLoadIdentity();
        
        glColor4f(0, 0, 0, gMoralAlpha * 0.5f);
        glBegin(GL_QUADS);
        glVertex2f(0, 0);
        glVertex2f(gWindowW, 0);
        glVertex2f(gWindowW, gWindowH);
        glVertex2f(0, gWindowH);
        glEnd();
        
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
        
        drawTitle("\"Protect nature before it's too late.\"",
                  gWindowH * 0.55f, 0.3f, 0.9f, 0.3f, gMoralAlpha);
        
        drawCenteredText("- THE LAST TREE -",
                         gWindowH * 0.45f, 1, 1, 1, gMoralAlpha * 0.7f,
                         GLUT_BITMAP_HELVETICA_18);
        
        if (gMoralAlpha > 0.9f) {
            drawCenteredText("Press R to replay  |  ESC to exit",
                             gWindowH * 0.1f, 0.7f, 0.7f, 0.7f, 0.5f,
                             GLUT_BITMAP_HELVETICA_12);
        }
    }
}

/* ── Fade Overlay ──────────────────────────────────────────────────────────── */

static void drawFadeOverlay(void) {
    if (gFadeAlpha < 0.01f) return;
    
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(-1, 1, -1, 1);
    
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    
    glColor4f(0, 0, 0, gFadeAlpha);
    glBegin(GL_QUADS);
    glVertex2f(-1, -1);
    glVertex2f( 1, -1);
    glVertex2f( 1,  1);
    glVertex2f(-1,  1);
    glEnd();
    
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

/* ── Progress Bar ──────────────────────────────────────────────────────────── */

static void drawProgressBar(void) {
    float totalElapsed = (gCurrentScene - 1) * SCENE_DURATION + gSceneTime;
    float progress = totalElapsed / TOTAL_DURATION;
    if (progress > 1.0f) progress = 1.0f;
    
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, gWindowW, 0, gWindowH);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    
    float barH = 4.0f;
    float barY = 3.0f;
    
    /* Background */
    glColor4f(0.2f, 0.2f, 0.2f, 0.5f);
    glBegin(GL_QUADS);
    glVertex2f(0, barY);
    glVertex2f(gWindowW, barY);
    glVertex2f(gWindowW, barY + barH);
    glVertex2f(0, barY + barH);
    glEnd();
    
    /* Progress fill — color coded by scene */
    float colors[][3] = {
        {0.2f, 0.8f, 0.3f},  /* Scene 1: green */
        {0.9f, 0.6f, 0.1f},  /* Scene 2: orange */
        {0.5f, 0.5f, 0.5f},  /* Scene 3: gray */
        {0.3f, 0.5f, 0.9f},  /* Scene 4: blue */
        {0.2f, 0.9f, 0.4f},  /* Scene 5: bright green */
    };
    int ci = gCurrentScene - 1;
    glColor4f(colors[ci][0], colors[ci][1], colors[ci][2], 0.8f);
    glBegin(GL_QUADS);
    glVertex2f(0, barY);
    glVertex2f(gWindowW * progress, barY);
    glVertex2f(gWindowW * progress, barY + barH);
    glVertex2f(0, barY + barH);
    glEnd();
    
    /* Scene dividers */
    glColor4f(1, 1, 1, 0.3f);
    int s;
    for (s = 1; s < 5; s++) {
        float divX = gWindowW * (s / 5.0f);
        glBegin(GL_LINES);
        glVertex2f(divX, barY);
        glVertex2f(divX, barY + barH);
        glEnd();
    }
    
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}

/* ── Title Screen (brief intro) ────────────────────────────────────────────── */

static void drawIntroOverlay(void) {
    if (gCurrentScene != 1 || gSceneTime > 4.0f) return;
    
    float alpha = 1.0f - smoothstep(2.5f, 4.0f, gSceneTime);
    if (alpha < 0.01f) return;
    
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, gWindowW, 0, gWindowH);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    
    glColor4f(0, 0, 0, alpha * 0.7f);
    glBegin(GL_QUADS);
    glVertex2f(0, 0);
    glVertex2f(gWindowW, 0);
    glVertex2f(gWindowW, gWindowH);
    glVertex2f(0, gWindowH);
    glEnd();
    
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    
    float titleFade = smoothstep(0.5f, 2.0f, gSceneTime) * alpha;
    drawTitle("THE LAST TREE", gWindowH * 0.6f,
              0.3f, 0.9f, 0.35f, titleFade);
    drawCenteredText("An Environmental Story", gWindowH * 0.5f,
                     0.8f, 0.85f, 0.7f, titleFade * 0.8f,
                     GLUT_BITMAP_HELVETICA_18);
    drawCenteredText("Made with OpenGL", gWindowH * 0.42f,
                     0.6f, 0.6f, 0.6f, titleFade * 0.5f,
                     GLUT_BITMAP_HELVETICA_12);
}

/* ── Main Render ───────────────────────────────────────────────────────────── */

static void display(void) {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    
    /* Draw sky gradient (behind everything) */
    drawSky();
    
    /* Setup 3D perspective */
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(gCamera.fov,
                   (float)gWindowW / (float)gWindowH,
                   0.1, 100.0);
    
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(gCamera.eye.x, gCamera.eye.y, gCamera.eye.z,
              gCamera.target.x, gCamera.target.y, gCamera.target.z,
              gCamera.up.x, gCamera.up.y, gCamera.up.z);
    
    /* Lighting */
    setupLighting();
    
    /* Background elements */
    drawMountains();
    
    /* Stars (visible in dark scenes) */
    float starAlpha = 0.0f;
    if (gCurrentScene == 4) starAlpha = 0.7f;
    else if (gCurrentScene == 3) starAlpha = 0.2f;
    else if (gCurrentScene == 5)
        starAlpha = lerpf(0.5f, 0.0f, gSceneTime / SCENE_DURATION);
    drawStars(starAlpha);
    
    /* Moon */
    if (gCurrentScene == 4) drawMoon(0.6f);
    
    /* Sun */
    if (gCurrentScene != 4) drawSun();
    
    /* Clouds */
    drawClouds();
    
    /* Ground */
    drawGround();
    
    /* River */
    drawRiver();
    
    /* Grass */
    float grassDensity = 0.0f;
    if (gCurrentScene == 1) grassDensity = 1.0f;
    else if (gCurrentScene == 2)
        grassDensity = 1.0f - gSceneTime / SCENE_DURATION;
    else if (gCurrentScene == 5)
        grassDensity = gRegrowthProgress;
    drawGrassPatches(grassDensity);
    drawFlowers(grassDensity * 0.8f);
    
    /* Trees */
    drawAllTrees();
    
    /* Birds */
    drawAllBirds();
    
    /* Buildings */
    if (gCurrentScene >= 3) drawAllBuildings();
    
    /* Machines */
    drawAllMachines();
    
    /* Child (Scene 5) */
    if (gCurrentScene == 5) {
        drawChild(gChildX, gTrees[12].pos.z + 2.0f);
    }
    
    /* Particles (smoke, leaves, rain, sparkles) */
    drawParticles();
    
    /* 2D Overlays */
    drawFadeOverlay();
    drawIntroOverlay();
    drawHUD();
    drawProgressBar();
    
    glutSwapBuffers();
}

/* ── Reshape ───────────────────────────────────────────────────────────────── */

static void reshape(int w, int h) {
    if (h == 0) h = 1;
    gWindowW = w;
    gWindowH = h;
    glViewport(0, 0, w, h);
}

/* ── Timer ─────────────────────────────────────────────────────────────────── */

static void timer(int value) {
    int now = glutGet(GLUT_ELAPSED_TIME);
    gDeltaTime = (now - gLastTime) / 1000.0f;
    if (gDeltaTime > 0.05f) gDeltaTime = 0.05f; /* cap */
    gLastTime = now;
    
    update(gDeltaTime);
    
    glutPostRedisplay();
    glutTimerFunc(16, timer, 0); /* ~60 FPS */
}

/* ── Keyboard ──────────────────────────────────────────────────────────────── */

static void jumpToScene(int scene) {
    gCurrentScene = scene;
    gSceneTime = 0.0f;
    gFadeAlpha = 1.0f;
    gFading = 1;
    gMoralAlpha = 0.0f;
    gNarrationAlpha = 0.0f;
    
    /* Reset state based on scene */
    int i;
    if (scene <= 1) {
        for (i = 0; i < gNumTrees; i++) {
            gTrees[i].alive = 1;
            gTrees[i].fallAngle = 0;
            gTrees[i].glowIntensity = 0;
            gTrees[i].regrowing = 0;
            gTrees[i].regrowScale = 0;
        }
        for (i = 0; i < gNumBirds; i++) {
            gBirds[i].alive = 1;
            gBirds[i].pos.x = randfRange(-15, 15);
            gBirds[i].pos.y = randfRange(6, 12);
            gBirds[i].vel.x = randfRange(-2, 2);
            gBirds[i].vel.y = 0;
        }
        for (i = 0; i < gNumBuildings; i++) {
            gBuildings[i].active = 0;
            gBuildings[i].currentHeight = 0;
        }
        gRiverAlpha = 1.0f;
        gChildVisible = 0;
        gRegrowthProgress = 0.0f;
    }
    
    /* Reset machines */
    for (i = 0; i < gNumMachines; i++) {
        gMachines[i].pos.x = 20.0f + i * 4.0f;
    }
}

static void keyboard(unsigned char key, int x, int y) {
    (void)x; (void)y;
    switch (key) {
        case 27: /* ESC */
            exit(0);
            break;
        case ' ':
            gPaused = !gPaused;
            break;
        case 'r': case 'R':
            initAll();
            break;
        case '1': jumpToScene(1); break;
        case '2': jumpToScene(2); break;
        case '3': jumpToScene(3); break;
        case '4': jumpToScene(4); break;
        case '5': jumpToScene(5); break;
        case '+': case '=':
            gSpeed += 0.5f;
            if (gSpeed > 10.0f) gSpeed = 10.0f;
            break;
        case '-': case '_':
            gSpeed -= 0.5f;
            if (gSpeed < 0.5f) gSpeed = 0.5f;
            break;
        case 'f': case 'F':
            gFullscreen = !gFullscreen;
            if (gFullscreen) {
                glutFullScreen();
            } else {
                glutReshapeWindow(WINDOW_W, WINDOW_H);
                glutPositionWindow(50, 50);
            }
            break;
    }
}

/* ── Main ──────────────────────────────────────────────────────────────────── */

int main(int argc, char** argv) {
    printf("============================================\n");
    printf("  THE LAST TREE - An OpenGL Animation\n");
    printf("============================================\n");
    printf("  Controls:\n");
    printf("    SPACE  - Pause/Resume\n");
    printf("    R      - Restart\n");
    printf("    1-5    - Jump to Scene\n");
    printf("    +/-    - Speed Up/Down\n");
    printf("    F      - Toggle Fullscreen\n");
    printf("    ESC    - Exit\n");
    printf("============================================\n\n");
    
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH | GLUT_MULTISAMPLE);
    glutInitWindowSize(WINDOW_W, WINDOW_H);
    glutInitWindowPosition(50, 50);
    glutCreateWindow("The Last Tree - An OpenGL Environmental Story");
    
    /* OpenGL setup */
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_NORMALIZE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glShadeModel(GL_SMOOTH);
    glClearColor(0, 0, 0, 1);
    
    /* Multisampling for smoother edges */
    glEnable(GL_MULTISAMPLE);
    
    /* Fog for atmosphere — neutral gray to preserve tree green */
    glEnable(GL_FOG);
    float fogColor[4] = {0.5f, 0.52f, 0.55f, 1.0f};
    glFogfv(GL_FOG_COLOR, fogColor);
    glFogf(GL_FOG_MODE, GL_EXP2);
    glFogf(GL_FOG_DENSITY, 0.012f);
    
    /* Point smoothing */
    glEnable(GL_POINT_SMOOTH);
    glEnable(GL_LINE_SMOOTH);
    glHint(GL_POINT_SMOOTH_HINT, GL_NICEST);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
    
    initAll();
    
    gLastTime = glutGet(GLUT_ELAPSED_TIME);
    
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutTimerFunc(16, timer, 0);
    
    glutMainLoop();
    return 0;
}
