// Mercedes-AMG G 63 (W463A) - Interactive Drivable 3D Model (freeglut / Code::Blocks)
// Built on the glossy Obsidian Black G 63 showroom model with full keyboard controls:
//   - Smooth keyboard driving (W/S throttle & reverse, A/D steering, B brake)
//   - Physically turning front wheels + velocity-matched rolling tire animation
//   - Smoothly animated opening front doors (F), hood with V8 engine bay (H),
//     rear cargo door with spare tire cover (T), or open/close all (O)
//   - Blinking hazard lights on hood turn-signal pods & rear corners (E)
//   - Headlights & tail lights toggle (L)
//   - Camera smoothly follows the G-Wagon as you drive around the concrete garage
//
// Controls:
//   W / S              : drive forward / reverse
//   A / D              : steer left / right (turns front wheels & steers when moving)
//   B                  : brake / stop
//   G                  : reset car position to center
//   O                  : toggle ALL doors, hood & rear door
//   F                  : toggle front left & right doors
//   H                  : toggle hood (reveals V8 Biturbo engine bay)
//   T                  : toggle rear cargo door (with spare tire)
//   L                  : toggle headlights & tail lights
//   E                  : toggle hazard blinkers
//   C                  : cycle paint colour (starts in Obsidian Black)
//   1 .. 6 / R         : preset camera views
//   SPACE              : toggle camera turntable auto-rotation
//   Arrow keys / Mouse : orbit camera   |   Scroll / + / - : zoom
//   ESC                : quit
//
// Linux (Code::Blocks):   -lglut -lGLU -lGL
// Windows (MinGW):        freeglut opengl32 glu32 winmm gdi32

#include <GL/glut.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>

static const float PI = 3.14159265f;

// ---------------- view & camera state ----------------
static const float START_TILT = 13.0f;
static const float START_YAW  = -128.0f;
static const float START_ZOOM = -8.6f;
static float rotX = START_TILT, rotY = START_YAW;
static float zoom = START_ZOOM;
static bool  autoRotate = false;
static int   lastX = 0, lastY = 0;
static bool  dragging = false;

// ---------------- interactive driving & door state ----------------
static float carX = 0.0f, carZ = 0.0f, carHeading = 0.0f; // degrees, +X is forward
static float carSpeed = 0.0f;
static float steerAngle = 0.0f;    // front wheel turn angle (-32..+32 deg)
static float wheelSpin  = 0.0f;

static bool  frontDoorsOpen = false;
static bool  hoodOpen       = false;
static bool  rearDoorOpen   = false;
static float frontDoorAng   = 0.0f; // animated 0..62 deg
static float hoodAng        = 0.0f; // animated 0..52 deg
static float rearDoorAng    = 0.0f; // animated 0..85 deg

static bool  lightsOn  = true;
static bool  hazardsOn = false;
static int   blinkTick = 0;

static bool keyState[256] = { false };

static GLuint bodyList = 0;
static GLuint reflList = 0;
static GLuint envTex   = 0;

// ---------------- G 63 dimensions ----------------
static const float AXLE_X   = 1.44f;       // wheelbase 2.88 m
static const float BODY_HW  = 0.89f;       // main body half-width
static const float FLARE_HW = 1.045f;      // wide AMG fender flare half-width
static const float GROUND_Y = -0.445f;     // flush tire-to-floor contact

// ---------------- paint colours (press C) ----------------
static const float PAINTS[][3] = {
    { 0.040f, 0.042f, 0.048f },   // Obsidian Black (default)
    { 0.88f,  0.89f,  0.91f  },   // Polar White
    { 0.38f,  0.40f,  0.43f  },   // Selenite Grey
    { 0.14f,  0.22f,  0.15f  },   // Manufaktur Olive Green
    { 0.50f,  0.52f,  0.54f  },   // Monza Grey Magno
    { 0.09f,  0.26f,  0.52f  },   // China Blue
    { 0.68f,  0.07f,  0.08f  }    // Hyacinth Red
};
static const char* PAINT_NAMES[] = {
    "Obsidian Black", "Polar White", "Selenite Grey", "Olive Green",
    "Monza Grey Magno", "China Blue", "Hyacinth Red"
};
static const int NPAINTS = (int)(sizeof(PAINTS) / sizeof(PAINTS[0]));
static int paintIdx = 0;

static bool reflPass = false;

static void paintColor(float k = 1.0f)
{
    if (reflPass) {
        float lum = 0.3f * PAINTS[paintIdx][0] + 0.6f * PAINTS[paintIdx][1] + 0.1f * PAINTS[paintIdx][2];
        glColor4f(1.0f, 1.0f, 1.0f, 0.46f * (1.0f - 0.35f * lum));
    } else {
        glColor3f(PAINTS[paintIdx][0] * k, PAINTS[paintIdx][1] * k, PAINTS[paintIdx][2] * k);
    }
}
static void trimColor(float r, float g, float b, float reflAlpha = 0.18f)
{
    if (reflPass) glColor4f(1.0f, 1.0f, 1.0f, reflAlpha);
    else          glColor3f(r, g, b);
}

// ---------------- math & primitive helpers ----------------
struct V3 { float x, y, z; };
static V3 mk(float x, float y, float z) { V3 v = { x, y, z }; return v; }
static V3 sub(V3 a, V3 b) { return mk(a.x - b.x, a.y - b.y, a.z - b.z); }
static V3 cross(V3 a, V3 b)
{
    return mk(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static float sst(float a, float b, float x)
{
    float t = (x - a) / (b - a);
    t = t < 0 ? 0 : (t > 1 ? 1 : t);
    return t * t * (3.0f - 2.0f * t);
}

static void setMat(float spec, float shin)
{
    GLfloat s[4] = { spec, spec, spec, 1.0f };
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, s);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, shin);
}

static void solidCylinder(double radius, double height, int slices, int stacks)
{
    GLUquadric* q = gluNewQuadric();
    gluQuadricNormals(q, GLU_SMOOTH);
    gluCylinder(q, radius, radius, height, slices, stacks);
    glPushMatrix(); glRotatef(180, 1, 0, 0); gluDisk(q, 0, radius, slices, 1); glPopMatrix();
    glPushMatrix(); glTranslatef(0, 0, (float)height); gluDisk(q, 0, radius, slices, 1); glPopMatrix();
    gluDeleteQuadric(q);
}

static void box(float x, float y, float z, float sx, float sy, float sz)
{
    glPushMatrix();
    glTranslatef(x, y, z);
    glScalef(sx, sy, sz);
    glutSolidCube(1.0);
    glPopMatrix();
}

static void beveledBox(float x, float y, float z, float sx, float sy, float sz, float b)
{
    box(x, y, z, sx - 2 * b, sy, sz);
    box(x, y, z, sx, sy - 2 * b, sz);
    box(x, y, z, sx, sy, sz - 2 * b);
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2) {
            glPushMatrix();
            glTranslatef(x + i * (sx * 0.5f - b), y - (sy * 0.5f - b), z + j * (sz * 0.5f - b));
            glRotatef(-90, 1, 0, 0);
            solidCylinder(b, sy - 2 * b, 18, 1);
            glPopMatrix();
        }
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2) {
            glPushMatrix();
            glTranslatef(x - (sx * 0.5f - b), y + i * (sy * 0.5f - b), z + j * (sz * 0.5f - b));
            glRotatef(90, 0, 1, 0);
            solidCylinder(b, sx - 2 * b, 18, 1);
            glPopMatrix();
        }
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2) {
            glPushMatrix();
            glTranslatef(x + i * (sx * 0.5f - b), y + j * (sy * 0.5f - b), z - (sz * 0.5f - b));
            solidCylinder(b, sz - 2 * b, 18, 1);
            glPopMatrix();
        }
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2)
            for (int k = -1; k <= 1; k += 2) {
                glPushMatrix();
                glTranslatef(x + i * (sx * 0.5f - b), y + j * (sy * 0.5f - b), z + k * (sz * 0.5f - b));
                glutSolidSphere(b, 14, 10);
                glPopMatrix();
            }
}

static void drawTube(V3 a, V3 b, float r, int slices)
{
    V3 d = sub(b, a);
    float len = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
    if (len < 1e-5f) return;
    V3 dn = mk(d.x / len, d.y / len, d.z / len);
    V3 axis = cross(mk(0, 0, 1), dn);
    float dot = dn.z;
    if (dot > 0.9999f) dot = 0.9999f;
    if (dot < -0.9999f) dot = -0.9999f;
    float angle = acosf(dot) * 180.0f / PI;

    glPushMatrix();
    glTranslatef(a.x, a.y, a.z);
    if (fabsf(axis.x) + fabsf(axis.y) + fabsf(axis.z) > 1e-5f)
        glRotatef(angle, axis.x, axis.y, axis.z);
    else if (dot < 0.0f)
        glRotatef(180.0f, 1, 0, 0);
    solidCylinder(r, len, slices, 1);
    glPopMatrix();

    glPushMatrix(); glTranslatef(a.x, a.y, a.z); glutSolidSphere(r, slices, 10); glPopMatrix();
    glPushMatrix(); glTranslatef(b.x, b.y, b.z); glutSolidSphere(r, slices, 10); glPopMatrix();
}

static void strokeText(const char* s, float h)
{
    float sc = h / 119.05f;
    glPushMatrix();
    glScalef(sc, sc, sc);
    for (; *s; s++) glutStrokeCharacter(GLUT_STROKE_ROMAN, *s);
    glPopMatrix();
}

static void mercedesStar(float r, float thickness)
{
    setMat(1.0f, 128.0f);
    trimColor(0.88f, 0.90f, 0.94f, 0.65f);
    glutSolidTorus(thickness * 0.95f, r, 16, 48);
    for (int k = 0; k < 3; k++) {
        glPushMatrix();
        glRotatef(90.0f + k * 120.0f, 0, 0, 1);
        glBegin(GL_TRIANGLES);
        glNormal3f(0.0f, 0.28f, 0.96f);
        glVertex3f(r * 0.97f, 0.0f, 0.0f);
        glVertex3f(0.0f, r * 0.145f, thickness * 1.4f);
        glVertex3f(0.0f, 0.0f, thickness * 2.25f);
        glNormal3f(0.0f, -0.28f, 0.96f);
        glVertex3f(r * 0.97f, 0.0f, 0.0f);
        glVertex3f(0.0f, 0.0f, thickness * 2.25f);
        glVertex3f(0.0f, -r * 0.145f, thickness * 1.4f);
        glEnd();
        glPopMatrix();
    }
    glPushMatrix();
    glScalef(1.0f, 1.0f, 0.85f);
    glutSolidSphere(r * 0.14f, 14, 10);
    glPopMatrix();
}

// ======================================================================
//  FLARED FENDER ARCHES
// ======================================================================
static void drawFenderFlare(float ax, int side)
{
    const float rIn  = 0.492f;
    const float rOut = 0.598f;
    const float zIn  = BODY_HW - 0.03f;
    const float zOut = FLARE_HW;
    const int N = 48;

    auto flarePt = [&](float t, float rad, float zOff) -> V3 {
        float a = lerpf(0.01f, PI - 0.01f, t);
        float px = ax + rad * cosf(a);
        float py = rad * sinf(a) - 0.02f;
        float maxY = (rad == rOut) ? 0.535f : 0.455f;
        if (py > maxY) py = lerpf(py, maxY, 0.62f);
        return mk(px, py, side * zOff);
    };

    if (!reflPass) {
        setMat(0.0f, 1.0f);
        glColor3f(0.016f, 0.016f, 0.020f);
        glBegin(GL_QUAD_STRIP);
        for (int k = 0; k <= N; k++) {
            float t = (float)k / N;
            float a = lerpf(0.01f, PI - 0.01f, t);
            V3 p1 = flarePt(t, rIn, 0.40f);
            V3 p2 = flarePt(t, rIn, zOut - 0.01f);
            glNormal3f(-cosf(a), -sinf(a), 0);
            glVertex3f(p1.x, p1.y, p1.z);
            glVertex3f(p2.x, p2.y, p2.z);
        }
        glEnd();
        glBegin(GL_TRIANGLE_FAN);
        glNormal3f(0, 0, (float)side);
        glVertex3f(ax, 0.0f, side * 0.40f);
        for (int k = 0; k <= N; k++) {
            V3 p = flarePt((float)k / N, rIn, 0.40f);
            glVertex3f(p.x, p.y, p.z);
        }
        glEnd();
    }

    setMat(1.0f, 128.0f);
    paintColor(1.0f);
    glBegin(GL_QUAD_STRIP);
    for (int k = 0; k <= N; k++) {
        float t = (float)k / N;
        float a = lerpf(0.01f, PI - 0.01f, t);
        V3 p1 = flarePt(t, rOut, zIn);
        V3 p2 = flarePt(t, rOut, zOut);
        glNormal3f(cosf(a) * 0.90f, sinf(a) * 0.90f, side * 0.25f);
        glVertex3f(p1.x, p1.y, p1.z);
        glNormal3f(cosf(a) * 0.72f, sinf(a) * 0.72f, side * 0.68f);
        glVertex3f(p2.x, p2.y, p2.z);
    }
    glEnd();
    glBegin(GL_QUAD_STRIP);
    for (int k = 0; k <= N; k++) {
        float t = (float)k / N;
        float a = lerpf(0.01f, PI - 0.01f, t);
        V3 p1 = flarePt(t, rOut, zOut);
        V3 p2 = flarePt(t, rIn,  zOut);
        glNormal3f(cosf(a) * 0.35f, sinf(a) * 0.35f, side * 0.92f);
        glVertex3f(p1.x, p1.y, p1.z);
        glNormal3f(-cosf(a) * 0.20f, -sinf(a) * 0.20f, side * 0.98f);
        glVertex3f(p2.x, p2.y, p2.z);
    }
    glEnd();
}

// ======================================================================
//  V8 BITURBO ENGINE BAY (revealed when pressing H to open the hood!)
// ======================================================================
static void drawEngineBay()
{
    // Dark recessed bay floor
    setMat(0.2f, 15.0f);
    glColor3f(0.05f, 0.05f, 0.06f);
    box(1.44f, 0.71f, 0.0f, 1.32f, 0.04f, 1.36f);

    // Massive AMG V8 Biturbo engine cover
    setMat(0.85f, 80.0f);
    glColor3f(0.16f, 0.17f, 0.20f);
    beveledBox(1.46f, 0.77f, 0.0f, 0.88f, 0.11f, 0.66f, 0.025f);
    // Silver AMG plaque plate + twin red accent strips
    setMat(1.0f, 120.0f);
    glColor3f(0.76f, 0.78f, 0.82f);
    box(1.44f, 0.83f, 0.0f, 0.42f, 0.015f, 0.22f);
    glColor3f(0.85f, 0.10f, 0.10f);
    box(1.44f, 0.83f,  0.22f, 0.72f, 0.016f, 0.04f);
    box(1.44f, 0.83f, -0.22f, 0.72f, 0.016f, 0.04f);
    // Intake manifold pipes & strut bars
    glColor3f(0.62f, 0.65f, 0.70f);
    drawTube(mk(1.22f, 0.80f, -0.45f), mk(1.22f, 0.80f, 0.45f), 0.022f, 12);
    drawTube(mk(1.75f, 0.78f, -0.38f), mk(1.15f, 0.78f, -0.48f), 0.032f, 12);
    drawTube(mk(1.75f, 0.78f,  0.38f), mk(1.15f, 0.78f,  0.48f), 0.032f, 12);
}

// ======================================================================
//  STATIC BODY SHELL (rebuilt only on paint / light changes)
// ======================================================================
static void drawMainShell()
{
    setMat(1.0f, 128.0f);
    paintColor(1.0f);

    // Lower body chassis tub
    beveledBox(0.02f, 0.38f, 0.0f, 4.42f, 0.80f, BODY_HW * 2.0f, 0.05f);

    // Tall iconic boxy G-Wagon cabin
    beveledBox(-0.77f, 1.15f, 0.0f, 2.78f, 0.78f, BODY_HW * 2.0f - 0.08f, 0.058f);

    // Gloss-black panoramic glass roof insert
    trimColor(0.015f, 0.020f, 0.026f, 0.52f);
    box(-0.62f, 1.545f, 0.0f, 1.85f, 0.014f, 1.18f);

    // Rain-gutter roof trim + rear roof spoiler lip
    trimColor(0.04f, 0.04f, 0.046f, 0.25f);
    box(-0.76f, 1.535f,  (BODY_HW - 0.032f), 2.76f, 0.024f, 0.030f);
    box(-0.76f, 1.535f, -(BODY_HW - 0.032f), 2.76f, 0.024f, 0.030f);
    box(-2.15f, 1.535f,  0.0f,               0.030f, 0.024f, (BODY_HW - 0.032f) * 2.0f);
    paintColor(1.0f);
    beveledBox(-2.14f, 1.56f, 0.0f, 0.16f, 0.048f, 1.62f, 0.016f);

    // Upright front A-pillars
    for (int s = -1; s <= 1; s += 2) {
        glPushMatrix();
        glTranslatef(0.68f, 1.16f, s * (BODY_HW - 0.085f));
        glRotatef(18.0f, 0, 0, 1);
        beveledBox(0.0f, 0.0f, 0.0f, 0.11f, 0.80f, 0.09f, 0.022f);
        glPopMatrix();
    }

    // Windshield header / frame
    paintColor(1.0f);
    glBegin(GL_QUADS);
    glNormal3f(0.95f, 0.31f, 0.0f);
    glVertex3f(0.80f, 0.78f,  BODY_HW - 0.05f);
    glVertex3f(0.80f, 0.78f, -BODY_HW + 0.05f);
    glVertex3f(0.56f, 1.51f, -BODY_HW + 0.08f);
    glVertex3f(0.56f, 1.51f,  BODY_HW - 0.08f);
    glEnd();

    // Chunky AMG front & rear bumpers
    setMat(0.98f, 122.0f);
    paintColor(1.0f);
    beveledBox(2.26f, 0.03f, 0.0f, 0.25f, 0.33f, FLARE_HW * 2.0f - 0.04f, 0.040f);
    beveledBox(-2.23f, 0.06f, 0.0f, 0.24f, 0.29f, FLARE_HW * 2.0f - 0.04f, 0.038f);

    // Brushed titanium lower skid plates
    trimColor(0.22f, 0.23f, 0.26f, 0.30f);
    beveledBox(2.30f, -0.115f, 0.0f, 0.17f, 0.075f, 1.18f, 0.015f);
    beveledBox(-2.25f, -0.075f, 0.0f, 0.17f, 0.075f, 1.18f, 0.015f);

    // Fender flares
    for (int s = -1; s <= 1; s += 2) {
        drawFenderFlare( AXLE_X, s);
        drawFenderFlare(-AXLE_X, s);
    }

    // Interior silhouettes (seats, dash, steering wheel) + V8 engine bay
    if (!reflPass) {
        drawEngineBay();
        setMat(0.2f, 15.0f);
        glColor3f(0.08f, 0.08f, 0.095f);
        box(0.48f, 0.86f, 0.0f, 0.28f, 0.20f, 1.44f);          // dashboard
        box(-0.08f, 0.56f, 0.0f, 0.72f, 0.22f, 0.24f);         // center console
        glPushMatrix();
        glTranslatef(0.30f, 0.92f, 0.38f);
        glRotatef(75, 0, 1, 0);
        glColor3f(0.10f, 0.10f, 0.12f);
        glutSolidTorus(0.018, 0.145, 8, 24);
        glPopMatrix();
        for (int s = -1; s <= 1; s += 2) {
            // Front AMG seats (visible when front doors open!)
            glColor3f(0.12f, 0.12f, 0.14f);
            beveledBox(-0.02f, 0.60f, s * 0.42f, 0.48f, 0.14f, 0.42f, 0.03f);
            beveledBox(-0.20f, 0.90f, s * 0.42f, 0.13f, 0.48f, 0.40f, 0.03f);
            beveledBox(-0.22f, 1.22f, s * 0.42f, 0.11f, 0.18f, 0.22f, 0.03f);
            // Rear headrests
            beveledBox(-1.02f, 1.18f, s * 0.40f, 0.11f, 0.18f, 0.22f, 0.03f);
        }
    }

    // Deeply tinted windshield, rear glass, and rear/cargo side windows
    setMat(1.0f, 128.0f);
    trimColor(0.014f, 0.018f, 0.024f, 0.56f);
    glBegin(GL_QUADS);
    glNormal3f(0.95f, 0.31f, 0.0f);
    glVertex3f(0.812f, 0.83f,  BODY_HW - 0.12f);
    glVertex3f(0.812f, 0.83f, -BODY_HW + 0.12f);
    glVertex3f(0.588f, 1.47f, -BODY_HW + 0.14f);
    glVertex3f(0.588f, 1.47f,  BODY_HW - 0.14f);
    glEnd();
    glBegin(GL_QUADS);
    glNormal3f(-1.0f, 0.0f, 0.0f);
    glVertex3f(-2.166f, 0.86f,  BODY_HW - 0.14f);
    glVertex3f(-2.166f, 1.45f,  BODY_HW - 0.14f);
    glVertex3f(-2.166f, 1.45f, -BODY_HW + 0.14f);
    glVertex3f(-2.166f, 0.86f, -BODY_HW + 0.14f);
    glEnd();
    for (int s = -1; s <= 1; s += 2) {
        float wz = s * (BODY_HW - 0.036f);
        // Rear passenger door window
        glBegin(GL_QUADS);
        glNormal3f(0, 0, (float)s);
        glVertex3f(-0.32f, 0.86f, wz);
        glVertex3f(-1.12f, 0.86f, wz);
        glVertex3f(-1.12f, 1.45f, wz);
        glVertex3f(-0.32f, 1.45f, wz);
        glEnd();
        // Cargo quarter window
        glBegin(GL_QUADS);
        glNormal3f(0, 0, (float)s);
        glVertex3f(-1.26f, 0.86f, wz);
        glVertex3f(-2.07f, 0.86f, wz);
        glVertex3f(-2.07f, 1.45f, wz);
        glVertex3f(-1.26f, 1.45f, wz);
        glEnd();
    }
}

static void drawFrontEnd()
{
    const float fx = 2.225f;

    // Panamericana grille surround & cavity
    setMat(1.0f, 125.0f);
    glColor3f(0.024f, 0.024f, 0.030f);
    beveledBox(fx - 0.005f, 0.495f, 0.0f, 0.065f, 0.365f, 1.02f, 0.042f);
    glColor3f(0.008f, 0.008f, 0.010f);
    box(fx + 0.008f, 0.495f, 0.0f, 0.042f, 0.305f, 0.94f);
    // 12 vertical chrome Panamericana AMG blades
    setMat(1.0f, 128.0f);
    glColor3f(0.80f, 0.82f, 0.86f);
    for (int i = 0; i < 12; i++) {
        float z = lerpf(-0.42f, 0.42f, i / 11.0f);
        if (fabsf(z) < 0.095f) continue;
        drawTube(mk(fx + 0.038f, 0.365f, z), mk(fx + 0.038f, 0.625f, z), 0.009f, 12);
    }
    // Central Mercedes-Benz star
    glPushMatrix();
    glTranslatef(fx + 0.042f, 0.495f, 0.0f);
    glRotatef(90, 0, 1, 0);
    glColor3f(0.016f, 0.016f, 0.020f);
    solidCylinder(0.138, 0.020, 36, 1);
    glTranslatef(0, 0, 0.024f);
    mercedesStar(0.132f, 0.015f);
    glPopMatrix();

    // Round LED headlights
    for (int s = -1; s <= 1; s += 2) {
        float hz = s * 0.68f, hy = 0.505f;
        setMat(0.95f, 115.0f);
        glColor3f(0.020f, 0.020f, 0.025f);
        beveledBox(fx - 0.004f, hy, hz, 0.072f, 0.305f, 0.305f, 0.034f);

        glPushMatrix();
        glTranslatef(fx + 0.034f, hy, hz);
        glRotatef(90, 0, 1, 0);
        glColor3f(0.04f, 0.045f, 0.055f);
        solidCylinder(0.118, 0.012, 36, 1);
        setMat(1.0f, 128.0f);
        glColor3f(lightsOn ? 0.55f : 0.20f, lightsOn ? 0.65f : 0.22f, lightsOn ? 0.80f : 0.28f);
        glTranslatef(0, 0, 0.014f);
        solidCylinder(0.052, 0.012, 24, 1);
        if (lightsOn) glDisable(GL_LIGHTING);
        glColor3f(lightsOn ? 0.98f : 0.42f, lightsOn ? 0.99f : 0.44f, lightsOn ? 1.0f : 0.48f);
        glutSolidTorus(0.011, 0.114, 18, 48);
        if (lightsOn) glEnable(GL_LIGHTING);
        glPopMatrix();
    }

    // Windshield wipers
    setMat(0.4f, 30.0f);
    glColor3f(0.04f, 0.04f, 0.045f);
    drawTube(mk(0.825f, 0.835f,  0.48f), mk(0.812f, 0.875f,  0.02f), 0.010f, 8);
    drawTube(mk(0.825f, 0.835f, -0.04f), mk(0.812f, 0.875f, -0.52f), 0.010f, 8);

    // Lower AMG bumper intakes & louvers
    setMat(0.25f, 18.0f);
    glColor3f(0.014f, 0.014f, 0.018f);
    box(2.382f, 0.03f,  0.0f,  0.03f, 0.19f, 0.72f);
    box(2.382f, 0.04f,  0.66f, 0.03f, 0.19f, 0.44f);
    box(2.382f, 0.04f, -0.66f, 0.03f, 0.19f, 0.44f);
    setMat(0.9f, 95.0f);
    glColor3f(0.065f, 0.068f, 0.075f);
    for (int s = -1; s <= 1; s += 2) {
        box(2.396f, 0.080f, s * 0.66f, 0.022f, 0.020f, 0.42f);
        box(2.396f, 0.000f, s * 0.66f, 0.022f, 0.020f, 0.42f);
    }

    // Front license plate ("G 63")
    setMat(0.25f, 12.0f);
    glColor3f(0.025f, 0.025f, 0.030f);
    box(2.402f, 0.065f, 0.0f, 0.02f, 0.12f, 0.46f);
    glDisable(GL_LIGHTING);
    glLineWidth(1.5f);
    glColor3f(0.94f, 0.94f, 0.96f);
    glPushMatrix();
    glTranslatef(2.416f, 0.032f, 0.125f);
    glRotatef(90, 0, 1, 0);
    strokeText("G 63", 0.062f);
    glPopMatrix();
    glEnable(GL_LIGHTING);

    // Gloss-black tubular front brush guard (bull bar)
    setMat(1.0f, 128.0f);
    glColor3f(0.032f, 0.034f, 0.040f);
    const float tr = 0.027f;
    drawTube(mk(2.49f,  0.225f, -0.45f), mk(2.49f,  0.225f, 0.45f), tr, 18);
    drawTube(mk(2.49f, -0.055f, -0.45f), mk(2.49f, -0.055f, 0.45f), tr, 18);
    drawTube(mk(2.49f, -0.085f, -0.45f), mk(2.49f,  0.265f, -0.45f), tr, 18);
    drawTube(mk(2.49f, -0.085f,  0.45f), mk(2.49f,  0.265f,  0.45f), tr, 18);
    for (int s = -1; s <= 1; s += 2) {
        drawTube(mk(2.49f,  0.225f, s * 0.45f), mk(2.45f,  0.225f, s * 0.93f), tr, 18);
        drawTube(mk(2.45f,  0.225f, s * 0.93f), mk(2.27f,  0.185f, s * 1.015f), tr, 18);
        drawTube(mk(2.27f,  0.185f, s * 1.015f), mk(2.27f, -0.045f, s * 1.015f), tr, 18);
        drawTube(mk(2.27f, -0.045f, s * 1.015f), mk(2.45f, -0.055f, s * 0.93f), tr, 18);
        drawTube(mk(2.45f, -0.055f, s * 0.93f), mk(2.49f, -0.055f, s * 0.45f), tr, 18);
        drawTube(mk(2.49f,  0.225f, s * 0.45f), mk(2.35f,  0.225f, s * 0.45f), tr * 0.85f, 14);
        drawTube(mk(2.49f, -0.055f, s * 0.45f), mk(2.35f, -0.055f, s * 0.45f), tr * 0.85f, 14);
    }
}

static void drawSideAndRearStatic()
{
    // Roof shark-fin antenna
    setMat(0.95f, 115.0f);
    glColor3f(0.03f, 0.03f, 0.036f);
    glBegin(GL_TRIANGLES);
    glNormal3f(0, 0.25f, 1);
    glVertex3f(-1.55f, 1.54f,  0.020f);
    glVertex3f(-1.76f, 1.54f,  0.020f);
    glVertex3f(-1.74f, 1.635f, 0.0f);
    glNormal3f(0, 0.25f, -1);
    glVertex3f(-1.55f, 1.54f, -0.020f);
    glVertex3f(-1.76f, 1.54f, -0.020f);
    glVertex3f(-1.74f, 1.635f, 0.0f);
    glEnd();

    for (int s = -1; s <= 1; s += 2) {
        float sz = s * (BODY_HW + 0.008f);
        // Fixed rear rub strip segments
        setMat(0.95f, 115.0f);
        glColor3f(0.045f, 0.045f, 0.052f);
        box(-1.22f, 0.465f, sz, 1.94f, 0.044f, 0.026f);
        box( 1.44f, 0.465f, sz, 1.44f, 0.044f, 0.026f);
        glColor3f(0.45f, 0.47f, 0.50f);
        box(-1.22f, 0.465f, sz + s * 0.013f, 1.90f, 0.011f, 0.008f);
        box( 1.44f, 0.465f, sz + s * 0.013f, 1.40f, 0.011f, 0.008f);

        // Rear door hinges & handle
        paintColor(0.94f);
        beveledBox(-0.27f, 0.62f, sz + s * 0.016f, 0.088f, 0.036f, 0.032f, 0.008f);
        beveledBox(-0.27f, 0.20f, sz + s * 0.016f, 0.088f, 0.036f, 0.032f, 0.008f);
        glColor3f(0.035f, 0.035f, 0.040f);
        beveledBox(-1.08f, 0.605f, sz + s * 0.020f, 0.145f, 0.034f, 0.034f, 0.008f);

        // Brushed running boards & twin side-exit exhausts
        setMat(1.0f, 128.0f);
        glColor3f(0.72f, 0.74f, 0.78f);
        beveledBox(0.0f, -0.07f, s * 0.945f, 1.90f, 0.066f, 0.245f, 0.018f);
        glColor3f(0.04f, 0.04f, 0.046f);
        for (int r = -1; r <= 1; r++)
            box(0.0f, -0.034f, s * (0.945f + r * 0.056f), 1.80f, 0.010f, 0.022f);

        for (int k = 0; k < 2; k++) {
            float ex = -0.58f - k * 0.148f;
            V3 inner = mk(ex, -0.145f, s * 0.74f);
            V3 outer = mk(ex - 0.03f, -0.145f, s * 1.045f);
            glColor3f(0.80f, 0.82f, 0.86f);
            drawTube(inner, outer, 0.043f, 24);
        }

        // Front fender V8 badge
        glDisable(GL_LIGHTING);
        glLineWidth(1.3f);
        glColor3f(0.80f, 0.82f, 0.86f);
        glPushMatrix();
        glTranslatef(0.95f, 0.56f, sz + s * 0.014f);
        if (s < 0) glRotatef(180, 0, 1, 0);
        strokeText("V8", 0.040f);
        glPopMatrix();
        glEnable(GL_LIGHTING);
    }

    // Rear license plate
    setMat(0.2f, 10.0f);
    glColor3f(0.035f, 0.035f, 0.042f);
    box(-2.352f, 0.08f, 0.0f, 0.02f, 0.12f, 0.44f);
    glDisable(GL_LIGHTING);
    glLineWidth(1.5f);
    glColor3f(0.94f, 0.94f, 0.96f);
    glPushMatrix();
    glTranslatef(-2.366f, 0.048f, -0.12f);
    glRotatef(-90, 0, 1, 0);
    strokeText("G 63", 0.062f);
    glPopMatrix();
    glEnable(GL_LIGHTING);
}

// ======================================================================
//  ANIMATED MOVING PARTS (DOORS, HOOD, REAR DOOR + SPARE, BLINKERS)
// ======================================================================
static void drawDynamicParts()
{
    bool blinkBright = hazardsOn && ((blinkTick / 16) % 2 == 0);

    // 1. Animated HOOD (hinged at rear edge x = 0.72, y = 0.80)
    glPushMatrix();
    glTranslatef(0.72f, 0.80f, 0.0f);
    glRotatef(hoodAng, 0, 0, 1); // tilts UP around Z axis!
    glTranslatef(-0.72f, -0.80f, 0.0f);

    setMat(1.0f, 128.0f);
    paintColor(1.0f);
    glPushMatrix();
    glTranslatef(1.44f, 0.775f, 0.0f);
    glRotatef(-2.2f, 0, 0, 1);
    beveledBox(0.0f, 0.03f, 0.0f, 1.52f, 0.12f, BODY_HW * 2.0f - 0.06f, 0.048f);
    glPopMatrix();
    beveledBox(1.43f, 0.842f, 0.0f, 1.24f, 0.042f, 1.12f, 0.020f);

    // Hood nose Mercedes emblem disc
    glPushMatrix();
    glTranslatef(2.11f, 0.822f, 0.0f);
    glRotatef(-90, 0, 1, 0);
    glRotatef(-90, 1, 0, 0);
    setMat(1.0f, 128.0f);
    glColor3f(0.82f, 0.84f, 0.88f);
    solidCylinder(0.046, 0.006, 20, 1);
    glPopMatrix();

    // Hood-mounted corner turn signal pods (blink bright amber when hazards ON!)
    for (int s = -1; s <= 1; s += 2) {
        float tz = s * 0.72f;
        setMat(0.95f, 118.0f);
        glColor3f(0.024f, 0.024f, 0.030f);
        beveledBox(1.89f, 0.842f, tz, 0.20f, 0.068f, 0.135f, 0.018f);
        if (blinkBright) glDisable(GL_LIGHTING);
        glColor3f(blinkBright ? 1.0f : 0.76f, blinkBright ? 0.58f : 0.78f, blinkBright ? 0.05f : 0.82f);
        box(1.988f, 0.847f, tz, 0.018f, 0.044f, 0.108f);
        if (blinkBright) glEnable(GL_LIGHTING);
    }
    glPopMatrix();

    // 2. Animated FRONT LEFT & RIGHT DOORS (hinged at x = 0.72, z = +/- BODY_HW)
    for (int s = -1; s <= 1; s += 2) {
        glPushMatrix();
        glTranslatef(0.72f, 0.0f, s * (BODY_HW + 0.012f));
        glRotatef(s * frontDoorAng, 0, 1, 0); // swings OUT cleanly from front hinges!
        glTranslatef(-0.72f, 0.0f, -s * (BODY_HW + 0.012f));

        float dz = s * (BODY_HW + 0.012f);
        // Door lower panel
        setMat(1.0f, 128.0f);
        paintColor(1.0f);
        box(0.24f, 0.40f, dz, 0.96f, 0.76f, 0.042f);
        // Door rub strip segment + chrome inlay
        glColor3f(0.045f, 0.045f, 0.052f);
        box(0.24f, 0.465f, dz + s * 0.018f, 0.96f, 0.044f, 0.022f);
        glColor3f(0.45f, 0.47f, 0.50f);
        box(0.24f, 0.465f, dz + s * 0.028f, 0.94f, 0.011f, 0.008f);
        // Exposed external hinges
        paintColor(0.94f);
        beveledBox(0.70f, 0.62f, dz + s * 0.018f, 0.088f, 0.036f, 0.032f, 0.008f);
        beveledBox(0.70f, 0.20f, dz + s * 0.018f, 0.088f, 0.036f, 0.032f, 0.008f);
        // Push-button door handle
        glColor3f(0.035f, 0.035f, 0.040f);
        beveledBox(-0.14f, 0.605f, dz + s * 0.022f, 0.145f, 0.034f, 0.034f, 0.008f);

        // Door upper window frame & tinted glass
        setMat(1.0f, 128.0f);
        trimColor(0.014f, 0.018f, 0.024f, 0.56f);
        glBegin(GL_QUADS);
        glNormal3f(0, 0, (float)s);
        glVertex3f( 0.64f, 0.86f, dz);
        glVertex3f(-0.18f, 0.86f, dz);
        glVertex3f(-0.18f, 1.44f, dz);
        glVertex3f( 0.46f, 1.44f, dz);
        glEnd();

        // AMG side mirror attached right to the door!
        setMat(1.0f, 125.0f);
        paintColor(1.0f);
        box(0.57f, 0.885f, s * (BODY_HW + 0.07f), 0.08f, 0.036f, 0.16f);
        beveledBox(0.55f, 0.915f, s * (BODY_HW + 0.21f), 0.145f, 0.112f, 0.215f, 0.030f);
        if (blinkBright) glDisable(GL_LIGHTING);
        glColor3f(blinkBright ? 1.0f : 0.96f, blinkBright ? 0.62f : 0.96f, blinkBright ? 0.08f : 1.0f);
        box(0.622f, 0.915f, s * (BODY_HW + 0.21f), 0.010f, 0.016f, 0.168f);
        if (blinkBright) glEnable(GL_LIGHTING);

        glPopMatrix();
    }

    // 3. Animated REAR CARGO DOOR + SPARE TIRE COVER (hinged at x=-2.205, z=-0.86)
    glPushMatrix();
    glTranslatef(-2.205f, 0.0f, -0.86f);
    glRotatef(rearDoorAng, 0, 1, 0); // swings wide open to the right!
    glTranslatef(2.205f, 0.0f, 0.86f);

    const float rx = -2.205f;
    // Hinges
    paintColor(0.94f);
    beveledBox(rx, 0.91f, -0.86f, 0.042f, 0.046f, 0.072f, 0.008f);
    beveledBox(rx, 0.42f, -0.86f, 0.042f, 0.046f, 0.072f, 0.008f);

    // Spare-tire hardcover + chrome wrap ring + Mercedes star
    glPushMatrix();
    glTranslatef(rx - 0.135f, 0.625f, 0.0f);
    glRotatef(-90, 0, 1, 0);
    setMat(1.0f, 128.0f);
    paintColor(1.0f);
    solidCylinder(0.455f, 0.255f, 48, 1);
    glutSolidTorus(0.022, 0.433, 16, 48);
    setMat(1.0f, 128.0f);
    glColor3f(0.84f, 0.86f, 0.90f);
    glPushMatrix();
    glTranslatef(0, 0, 0.252f);
    glutSolidTorus(0.024, 0.446, 18, 48);
    glTranslatef(0, 0, 0.018f);
    mercedesStar(0.142f, 0.016f);
    glPopMatrix();
    glPopMatrix();

    glPopMatrix();

    // 4. Rear LED tail lights + hazard indicators
    for (int s = -1; s <= 1; s += 2) {
        setMat(1.0f, 125.0f);
        glColor3f(0.24f, 0.02f, 0.02f);
        beveledBox(rx - 0.01f, 0.345f, s * 0.72f, 0.052f, 0.125f, 0.27f, 0.020f);
        if (lightsOn || blinkBright) glDisable(GL_LIGHTING);
        glColor3f(lightsOn ? 1.0f : 0.45f, lightsOn ? 0.10f : 0.04f, lightsOn ? 0.08f : 0.04f);
        box(rx - 0.037f, 0.365f, s * 0.72f, 0.01f, 0.020f, 0.22f);
        glColor3f(blinkBright ? 1.0f : (lightsOn ? 1.0f : 0.45f),
                  blinkBright ? 0.60f : (lightsOn ? 0.10f : 0.04f),
                  blinkBright ? 0.05f : (lightsOn ? 0.08f : 0.04f));
        box(rx - 0.037f, 0.325f, s * 0.72f, 0.01f, 0.020f, 0.22f);
        if (lightsOn || blinkBright) glEnable(GL_LIGHTING);
    }
}

static void rebuildBody()
{
    if (bodyList) glDeleteLists(bodyList, 1);
    if (reflList) glDeleteLists(reflList, 1);

    bodyList = glGenLists(1);
    glNewList(bodyList, GL_COMPILE);
    reflPass = false;
    drawMainShell();
    drawFrontEnd();
    drawSideAndRearStatic();
    glEndList();

    reflList = glGenLists(1);
    glNewList(reflList, GL_COMPILE);
    reflPass = true;
    drawMainShell();
    reflPass = false;
    glEndList();
}

// ======================================================================
//  22-INCH AMG WHEELS (front wheels physically steer with A / D!)
// ======================================================================
static void wheel(float x, float zc, int side, float steerDeg)
{
    GLUquadric* q = gluNewQuadric();
    gluQuadricNormals(q, GLU_SMOOTH);

    glPushMatrix();
    glTranslatef(x, 0.0f, side * zc);
    glRotatef(steerDeg, 0, 1, 0);          // real front-wheel steering!
    if (side < 0) glRotatef(180, 0, 1, 0);

    // Red AMG brake caliper (steers with hub, doesn't spin!)
    setMat(0.7f, 60.0f);
    glColor3f(0.82f, 0.05f, 0.05f);
    glPushMatrix();
    glRotatef(28, 0, 0, 1);
    glTranslatef(0.245f, 0, -0.015f);
    beveledBox(0, 0, 0, 0.115f, 0.19f, 0.088f, 0.018f);
    glPopMatrix();

    glRotatef(-wheelSpin, 0, 0, 1);

    // Chunky tire + tread ribs
    setMat(0.08f, 8.0f);
    glColor3f(0.042f, 0.042f, 0.046f);
    glPushMatrix();
    glScalef(1.0f, 1.0f, 1.62f);
    glutSolidTorus(0.092, 0.353, 24, 56);
    glPopMatrix();

    // Inner barrel, rotor, machined lip
    setMat(0.85f, 75.0f);
    glColor3f(0.055f, 0.055f, 0.062f);
    glPushMatrix(); glTranslatef(0, 0, -0.145f); gluCylinder(q, 0.320, 0.320, 0.255, 48, 1); glPopMatrix();
    setMat(0.95f, 100.0f);
    glColor3f(0.58f, 0.60f, 0.64f);
    glPushMatrix(); glTranslatef(0, 0, -0.052f); solidCylinder(0.272, 0.028, 48, 1); glPopMatrix();
    setMat(1.0f, 128.0f);
    glColor3f(0.82f, 0.84f, 0.88f);
    glPushMatrix(); glTranslatef(0, 0, 0.110f); glutSolidTorus(0.0095, 0.320, 14, 56); glPopMatrix();

    // Center hub + 7 split Y-spokes
    setMat(0.75f, 65.0f);
    glColor3f(0.062f, 0.062f, 0.070f);
    glPushMatrix(); glTranslatef(0, 0, -0.06f); solidCylinder(0.095, 0.165, 36, 1); glPopMatrix();
    for (int i = 0; i < 7; i++) {
        float baseA = i * (360.0f / 7.0f) * PI / 180.0f;
        for (int k = -1; k <= 1; k += 2) {
            float a1 = baseA + k * 0.06f;
            float a2 = baseA + k * 0.22f;
            V3 pIn  = mk(0.092f * cosf(a1), 0.092f * sinf(a1), 0.068f);
            V3 pOut = mk(0.312f * cosf(a2), 0.312f * sinf(a2), 0.102f);
            drawTube(pIn, pOut, 0.014f, 10);
        }
    }

    // Center cap star
    glPushMatrix();
    glTranslatef(0, 0, 0.108f);
    mercedesStar(0.044f, 0.006f);
    glPopMatrix();

    glPopMatrix();
    gluDeleteQuadric(q);
}

static void drawWheels()
{
    const float zc = FLARE_HW - 0.165f;
    wheel( AXLE_X, zc,  1, steerAngle);
    wheel( AXLE_X, zc, -1, steerAngle);
    wheel(-AXLE_X, zc,  1, 0.0f);
    wheel(-AXLE_X, zc, -1, 0.0f);
}

// ======================================================================
//  GARAGE ENVIRONMENT & SPHERE-MAP REFLECTIONS
// ======================================================================
static void makeEnvTexture()
{
    const int N = 256;
    static unsigned char img[256 * 256 * 3];
    for (int j = 0; j < N; j++)
        for (int i = 0; i < N; i++) {
            float dx = (i + 0.5f) / N * 2.0f - 1.0f, dy = (j + 0.5f) / N * 2.0f - 1.0f;
            float r2 = dx * dx + dy * dy, c;
            if (r2 >= 1.0f) { dx *= 0.7f; dy *= 0.7f; r2 = dx * dx + dy * dy; }
            float nz = sqrtf(1.0f - r2);
            float Rx = 2 * nz * dx, Ry = 2 * nz * dy, Rz = 2 * nz * nz - 1.0f;
            if (Ry > 0) c = 0.44f + 0.28f * sqrtf(Ry);
            else        c = 0.06f + 0.38f * expf(Ry * 7.5f);
            float strip1 = (1 - sst(0.03f, 0.09f, fabsf(Rz - 0.28f))) * sst(0.45f, 0.60f, Ry);
            float strip2 = (1 - sst(0.03f, 0.09f, fabsf(Rz + 0.28f))) * sst(0.45f, 0.60f, Ry);
            float horizon = (1 - sst(0.02f, 0.14f, fabsf(Ry - 0.06f))) * 0.55f;
            float side = (1 - sst(0.05f, 0.13f, fabsf(fabsf(Rx) - 0.82f))) * sst(-0.04f, 0.12f, Ry) * (1 - sst(0.55f, 0.72f, Ry));
            c += 1.30f * (strip1 + strip2) + 0.90f * side + horizon;
            if (c > 1.0f) c = 1.0f;
            unsigned char* p = &img[(j * N + i) * 3];
            p[0] = (unsigned char)(c * 244);
            p[1] = (unsigned char)(c * 247);
            p[2] = (unsigned char)(c * 252);
        }
    glGenTextures(1, &envTex);
    glBindTexture(GL_TEXTURE_2D, envTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, N, N, 0, GL_RGB, GL_UNSIGNED_BYTE, img);
}

static void drawReflections()
{
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, envTex);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glTexGeni(GL_S, GL_TEXTURE_GEN_MODE, GL_SPHERE_MAP);
    glTexGeni(GL_T, GL_TEXTURE_GEN_MODE, GL_SPHERE_MAP);
    glEnable(GL_TEXTURE_GEN_S);
    glEnable(GL_TEXTURE_GEN_T);
    glCallList(reflList);
    glDisable(GL_TEXTURE_GEN_S);
    glDisable(GL_TEXTURE_GEN_T);
    glDisable(GL_TEXTURE_2D);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

static const float BG[3] = { 0.11f, 0.115f, 0.125f };

static void drawGround()
{
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Wide drivable polished concrete floor
    glBegin(GL_QUADS);
    glColor4f(0.24f, 0.25f, 0.27f, 0.80f);
    glVertex3f(-80.0f, GROUND_Y, -80.0f);
    glVertex3f( 80.0f, GROUND_Y, -80.0f);
    glVertex3f( 80.0f, GROUND_Y,  80.0f);
    glVertex3f(-80.0f, GROUND_Y,  80.0f);
    glEnd();

    // Subtle parking-garage grid & bay markings so movement feels crisp and tangible
    glLineWidth(1.5f);
    glColor4f(0.75f, 0.77f, 0.82f, 0.18f);
    glBegin(GL_LINES);
    for (int g = -40; g <= 40; g += 4) {
        glVertex3f((float)g, GROUND_Y + 0.001f, -40.0f);
        glVertex3f((float)g, GROUND_Y + 0.001f,  40.0f);
        glVertex3f(-40.0f,   GROUND_Y + 0.001f, (float)g);
        glVertex3f( 40.0f,   GROUND_Y + 0.001f, (float)g);
    }
    glEnd();

    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

static void drawCarShadow()
{
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(0, 0, 0, 0.72f);
    glVertex3f(0, GROUND_Y + 0.002f, 0);
    glColor4f(0, 0, 0, 0.0f);
    for (int k = 0; k <= 40; k++) {
        float a = 2.0f * PI * k / 40.0f;
        glVertex3f(3.0f * cosf(a), GROUND_Y + 0.002f, 1.55f * sinf(a));
    }
    glEnd();
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

static void drawWholeCar()
{
    glCallList(bodyList);
    drawDynamicParts();
    drawWheels();
}

// ======================================================================
//  DISPLAY, PHYSICS & INPUT CALLBACKS
// ======================================================================
static void updateTitle()
{
    char buf[220];
    snprintf(buf, sizeof(buf),
             "AMG G 63 | %s | Spd:%.0f | W/S:Drive A/D:Steer F:Doors H:Hood T:Rear O:All L:Lights E:Hazard",
             PAINT_NAMES[paintIdx], fabsf(carSpeed) * 140.0f);
    glutSetWindowTitle(buf);
}

static void display()
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();

    GLfloat l0[] = {  4.5f, 9.0f,  6.5f, 1.0f };
    GLfloat l1[] = { -6.5f, 4.5f, -3.5f, 1.0f };
    GLfloat l2[] = {  0.0f, 4.5f, -9.5f, 1.0f };
    GLfloat l3[] = {  0.0f, 0.8f,  7.0f, 1.0f };
    glLightfv(GL_LIGHT0, GL_POSITION, l0);
    glLightfv(GL_LIGHT1, GL_POSITION, l1);
    glLightfv(GL_LIGHT2, GL_POSITION, l2);
    glLightfv(GL_LIGHT3, GL_POSITION, l3);

    // Follow camera smoothly orbits around the car's current world position
    glTranslatef(0.0f, -0.46f, zoom);
    glRotatef(rotX, 1, 0, 0);
    glRotatef(rotY, 0, 1, 0);
    glTranslatef(-carX, 0.0f, -carZ);

    // Mirror reflection of the G-Wagon beneath the glossy concrete floor
    glPushMatrix();
    glTranslatef(carX, GROUND_Y, carZ);
    glRotatef(carHeading, 0, 1, 0);
    glScalef(1.0f, -1.0f, 1.0f);
    glTranslatef(0.0f, -GROUND_Y, 0.0f);
    drawWholeCar();
    glPopMatrix();

    drawGround();

    // Actual G-Wagon in world space
    glPushMatrix();
    glTranslatef(carX, 0.0f, carZ);
    glRotatef(carHeading, 0, 1, 0);
    drawCarShadow();
    drawWholeCar();
    drawReflections();
    glPopMatrix();

    glutSwapBuffers();
}

static void reshape(int w, int h)
{
    if (h == 0) h = 1;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(36.0, (double)w / h, 0.5, 160.0);
    glMatrixMode(GL_MODELVIEW);
}

static void timer(int)
{
    blinkTick++;
    if (autoRotate) rotY += 0.55f;

    // Smooth throttle / reverse (W/S)
    if (keyState['w'] || keyState['W'])      carSpeed += 0.012f;
    else if (keyState['s'] || keyState['S']) carSpeed -= 0.010f;
    else                                     carSpeed *= 0.94f; // coasting drag

    if (carSpeed >  0.34f) carSpeed =  0.34f;
    if (carSpeed < -0.18f) carSpeed = -0.18f;
    if (fabsf(carSpeed) < 0.001f) carSpeed = 0.0f;

    // Smooth front-wheel steering (A/D)
    if (keyState['a'] || keyState['A'])      steerAngle += 2.2f;
    else if (keyState['d'] || keyState['D']) steerAngle -= 2.2f;
    else                                     steerAngle *= 0.86f; // self-centering
    if (steerAngle >  32.0f) steerAngle =  32.0f;
    if (steerAngle < -32.0f) steerAngle = -32.0f;

    // Move car along its heading and turn smoothly when moving
    if (fabsf(carSpeed) > 0.0f) {
        float dirSign = (carSpeed >= 0.0f) ? 1.0f : -1.0f;
        carHeading += steerAngle * 0.14f * (fabsf(carSpeed) / 0.18f) * dirSign;
        float rad = carHeading * PI / 180.0f;
        carX += carSpeed * cosf(rad);
        carZ -= carSpeed * sinf(rad);
        wheelSpin += carSpeed * 128.0f;
    }

    // Smooth door / hood / rear door animations
    float tFront = frontDoorsOpen ? 62.0f : 0.0f;
    float tHood  = hoodOpen       ? 52.0f : 0.0f;
    float tRear  = rearDoorOpen   ? 82.0f : 0.0f;
    frontDoorAng += (tFront - frontDoorAng) * 0.12f;
    hoodAng      += (tHood  - hoodAng)      * 0.12f;
    rearDoorAng  += (tRear  - rearDoorAng)  * 0.12f;

    if (blinkTick % 8 == 0) updateTitle();
    glutPostRedisplay();
    glutTimerFunc(16, timer, 0);
}

static void clampTilt()
{
    if (rotX > 89.0f) rotX = 89.0f;
    if (rotX < -2.0f) rotX = -2.0f;
}

static void setView(float tilt, float yaw)
{
    rotX = tilt; rotY = yaw; zoom = START_ZOOM; autoRotate = false;
}

static void keyboard(unsigned char key, int, int)
{
    keyState[key] = true;
    switch (key) {
        case 27: exit(0); break;
        case ' ': autoRotate = !autoRotate; break;
        case 'b': case 'B': carSpeed = 0.0f; break;
        case 'g': case 'G':
            carX = 0.0f; carZ = 0.0f; carHeading = 0.0f;
            carSpeed = 0.0f; steerAngle = 0.0f;
            break;
        case 'f': case 'F': frontDoorsOpen = !frontDoorsOpen; break;
        case 'h': case 'H': hoodOpen       = !hoodOpen;       break;
        case 't': case 'T': rearDoorOpen   = !rearDoorOpen;   break;
        case 'o': case 'O': {
            bool anyClosed = !(frontDoorsOpen && hoodOpen && rearDoorOpen);
            frontDoorsOpen = anyClosed;
            hoodOpen       = anyClosed;
            rearDoorOpen   = anyClosed;
            break;
        }
        case 'e': case 'E': hazardsOn = !hazardsOn; break;
        case 'l': case 'L':
            lightsOn = !lightsOn;
            rebuildBody();
            break;
        case 'r': case 'R':
        case '1': setView(START_TILT, START_YAW); break;
        case '2': setView(2.0f, 180.0f);          break;
        case '3': setView(3.5f, -90.0f);          break;
        case '4': setView(4.0f, 90.0f);           break;
        case '5': setView(89.0f, 180.0f);         break;
        case '6': setView(12.0f, 52.0f);          break;
        case 'c': case 'C':
            paintIdx = (paintIdx + 1) % NPAINTS;
            rebuildBody();
            updateTitle();
            break;
        case '+': case '=': if (zoom < -3.6f) zoom += 0.45f; break;
        case '-': case '_': if (zoom > -24.0f) zoom -= 0.45f; break;
    }
}

static void keyboardUp(unsigned char key, int, int)
{
    keyState[key] = false;
}

static void special(int key, int, int)
{
    switch (key) {
        case GLUT_KEY_LEFT:  rotY -= 5; break;
        case GLUT_KEY_RIGHT: rotY += 5; break;
        case GLUT_KEY_UP:    rotX -= 5; break;
        case GLUT_KEY_DOWN:  rotX += 5; break;
    }
    clampTilt();
}

static void mouse(int button, int state, int x, int y)
{
    if (button == GLUT_LEFT_BUTTON) {
        dragging = (state == GLUT_DOWN);
        lastX = x; lastY = y;
    } else if (button == 3 && state == GLUT_DOWN) {
        if (zoom < -3.6f) zoom += 0.4f;
    } else if (button == 4 && state == GLUT_DOWN) {
        if (zoom > -24.0f) zoom -= 0.4f;
    }
}

static void motion(int x, int y)
{
    if (!dragging) return;
    rotY += (x - lastX) * 0.5f;
    rotX += (y - lastY) * 0.5f;
    clampTilt();
    lastX = x; lastY = y;
}

static void init()
{
    glClearColor(BG[0], BG[1], BG[2], 1.0f);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
    glEnable(GL_LIGHT2);
    glEnable(GL_LIGHT3);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_NORMALIZE);
    glShadeModel(GL_SMOOTH);
    glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE);

    GLfloat amb0[]  = { 0.25f, 0.25f, 0.28f, 1.0f };
    GLfloat dif0[]  = { 0.92f, 0.92f, 0.90f, 1.0f };
    GLfloat spec0[] = { 1.00f, 1.00f, 1.00f, 1.0f };
    glLightfv(GL_LIGHT0, GL_AMBIENT,  amb0);
    glLightfv(GL_LIGHT0, GL_DIFFUSE,  dif0);
    glLightfv(GL_LIGHT0, GL_SPECULAR, spec0);

    GLfloat dif1[]  = { 0.44f, 0.46f, 0.52f, 1.0f };
    GLfloat spec1[] = { 0.38f, 0.38f, 0.42f, 1.0f };
    glLightfv(GL_LIGHT1, GL_DIFFUSE,  dif1);
    glLightfv(GL_LIGHT1, GL_SPECULAR, spec1);

    GLfloat dif2[]  = { 0.38f, 0.46f, 0.60f, 1.0f };
    GLfloat spec2[] = { 0.78f, 0.84f, 0.95f, 1.0f };
    glLightfv(GL_LIGHT2, GL_DIFFUSE,  dif2);
    glLightfv(GL_LIGHT2, GL_SPECULAR, spec2);

    GLfloat dif3[]  = { 0.26f, 0.27f, 0.30f, 1.0f };
    GLfloat spec3[] = { 0.28f, 0.28f, 0.32f, 1.0f };
    glLightfv(GL_LIGHT3, GL_DIFFUSE,  dif3);
    glLightfv(GL_LIGHT3, GL_SPECULAR, spec3);

    makeEnvTexture();
    rebuildBody();
}

int main(int argc, char** argv)
{
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(1200, 700);
    glutInitWindowPosition(80, 45);
    int win = glutCreateWindow("Mercedes-AMG G 63 - Interactive");
    if (win <= 0) {
        fprintf(stderr, "Failed to create OpenGL window.\n");
        return 1;
    }

    init();
    updateTitle();
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutKeyboardUpFunc(keyboardUp);
    glutSpecialFunc(special);
    glutMouseFunc(mouse);
    glutMotionFunc(motion);
    glutTimerFunc(16, timer, 0);

    glutMainLoop();
    return 0;
}
