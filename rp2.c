#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <GL/glut.h>
#include <math.h>
#include "GLMetaseq.h"

#define M_PI 3.14159265358979323846
#define MAX_PARTICLES 1000

typedef struct {
    float x, y, z;
    float vx, vy, vz;
    float life;
} Particle;

Particle particles[MAX_PARTICLES];
int sunExploded = 0;
int viewMode = 0; // 0: Free View, 1: Sun View, 2: Explosion, 3: Revival

MQO_MODEL hayabusa_model;
MQO_MODEL hayabusa2_model;

GLuint texSun, texMercury, texVenus, texEarth, texMoon, texMars;
GLuint texJupiter, texSaturn, texUranus, texNeptune, texPluto;
GLuint texGalaxy;

GLUquadric* sphereQuad;
GLUquadric* skyQuad;

int year = 0, day = 0;
int samplingTime = 50;

unsigned char mouseFlag = GL_FALSE;
int xStart, yStart;
double xAngle = 0.0, yAngle = 0.0;
GLuint loadTexturePPM(const char* filename) {
    FILE* fp;
    int width, height, maxval;
    char buf[256];
    GLuint texID;

    if (fopen_s(&fp, filename, "rb") != 0) {
        printf("Cannot open %s\n", filename);
        exit(1);
    }

    fgets(buf, 256, fp);
    do { fgets(buf, 256, fp); } while (buf[0] == '#');
    sscanf(buf, "%d %d", &width, &height);
    fgets(buf, 256, fp);
    sscanf(buf, "%d", &maxval);

    unsigned char* image = (unsigned char*)malloc(3 * width * height);
    fread(image, 3, width * height, fp);
    fclose(fp);

    glGenTextures(1, &texID);
    glBindTexture(GL_TEXTURE_2D, texID);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0,
        GL_RGB, GL_UNSIGNED_BYTE, image);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    free(image);
    return texID;
}

void initParticles() {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        float theta = ((float)rand() / RAND_MAX) * 2 * M_PI;
        float phi = ((float)rand() / RAND_MAX) * M_PI;
        float speed = ((float)rand() / RAND_MAX) * 0.1f + 0.05f;

        particles[i].x = 0;
        particles[i].y = 0;
        particles[i].z = 0;

        particles[i].vx = speed * sinf(phi) * cosf(theta);
        particles[i].vy = speed * cosf(phi);
        particles[i].vz = speed * sinf(phi) * sinf(theta);

        particles[i].life = 1.0f;
    }
}

void drawParticles() {
    glDisable(GL_LIGHTING);
    glPointSize(2.0f);
    glBegin(GL_POINTS);
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (particles[i].life > 0) {
            glColor4f(1.0f, particles[i].life, 0.0f, particles[i].life);
            glVertex3f(particles[i].x, particles[i].y, particles[i].z);
        }
    }
    glEnd();
    glEnable(GL_LIGHTING);
}

void drawLabel(const char* text, float x, float y, float z) {
    glDisable(GL_LIGHTING);
    glColor3f(1, 1, 1);
    glRasterPos3f(x, y, z);
    while (*text) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, *text++);
    glEnable(GL_LIGHTING);
}
void drawOrbit(float r) {
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 100; i++) {
        float a = 2 * M_PI * i / 100.0f;
        glVertex3f(cosf(a) * r, 0, sinf(a) * r);
    }
    glEnd();
}

void drawEllipticalOrbit(float a, float b, float tilt) {
    glPushMatrix();
    glRotatef(tilt, 0, 0, 1);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 100; i++) {
        float ang = 2 * M_PI * i / 100.0f;
        glVertex3f(a * cosf(ang), 0, b * sinf(ang));
    }
    glEnd();
    glPopMatrix();
}

void drawGalaxyBackground() {
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, texGalaxy);

    glPushMatrix();
    gluQuadricTexture(skyQuad, GL_TRUE);
    gluQuadricOrientation(skyQuad, GLU_INSIDE);
    gluSphere(skyQuad, 50.0, 40, 40);
    glPopMatrix();

    glDisable(GL_TEXTURE_2D);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}
void myDisplay(void) {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();

    drawGalaxyBackground();

    struct {
        GLuint tex;
        float radius;
        float dist;
        float yearRatio;
        float tilt;
        const char* name;
    } planets[] = {
        {texSun, 1.0f, 0.0f, 0.0f, 0.0f, "Sun"},
        {texMercury, 0.2f, 3.0f, 1 / 0.241f, 0.0f, "Mercury"},
        {texVenus, 0.25f, 4.0f, 1 / 0.615f, 0.0f, "Venus"},
        {texEarth, 0.3f, 5.0f, 1.0f, 0.0f, "Earth"},
        {texMars, 0.25f, 6.0f, 1 / 1.88f, 0.0f, "Mars"},
        {texJupiter, 0.5f, 7.5f, 1 / 11.86f, 0.0f, "Jupiter"},
        {texSaturn, 0.3f, 8.5f, 1 / 29.4f, 0.0f, "Saturn"},
        {texUranus, 0.35f, 9.5f, 1 / 84.01f, 0.0f, "Uranus"},
        {texNeptune, 0.35f, 10.5f, 1 / 164.8f, 0.0f, "Neptune"},
        {texPluto, 0.15f, 11.5f, 1 / 248.0f, 17.0f, "Pluto"}
    };

    float eyeX = 20.0f * sinf(yAngle * M_PI / 180.0f) * cosf(xAngle * M_PI / 180.0f);
    float eyeY = 20.0f * sinf(xAngle * M_PI / 180.0f);
    float eyeZ = 20.0f * cosf(yAngle * M_PI / 180.0f) * cosf(xAngle * M_PI / 180.0f);

    if (viewMode == 0 || viewMode == 2 || viewMode == 3) {
        gluLookAt(eyeX, eyeY, eyeZ, 0, 0, 0, 0, 1, 0);
    }
    else if (viewMode == 1) {
        float camDist = 2.0f;
        gluLookAt(camDist * sinf(yAngle * M_PI / 180.0f) * cosf(xAngle * M_PI / 180.0f),
            camDist * sinf(xAngle * M_PI / 180.0f),
            camDist * cosf(yAngle * M_PI / 180.0f) * cosf(xAngle * M_PI / 180.0f),
            0, 0, 0,
            0, 1, 0);
    }

    GLfloat lightPos[] = { 0,0,0,1 };
    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);

    glDisable(GL_LIGHTING);
    for (int i = 1; i <= 8; i++) drawOrbit(2.0f + i);
    drawEllipticalOrbit(11.5f, 9.5f, 17.0f);
    glEnable(GL_LIGHTING);

    for (int i = 0; i < 10; i++) {
        glPushMatrix();
        if (i == 9) glRotatef(planets[i].tilt, 0, 0, 1);
        glRotated(year * planets[i].yearRatio, 0, 1, 0);
        glTranslated(planets[i].dist, 0, 0);

        if (i == 0) {
            if (viewMode == 1) {
                // 太陽視点は太陽非表示
            }
            else if (sunExploded) {
                drawParticles(); // 太陽はパーティクルのみ
            }
            else {
                GLfloat emit[] = { 1,1,0.5,1 };
                glMaterialfv(GL_FRONT, GL_EMISSION, emit);
                glEnable(GL_TEXTURE_2D);
                glBindTexture(GL_TEXTURE_2D, texSun);
                gluSphere(sphereQuad, planets[i].radius, 30, 30);
                glDisable(GL_TEXTURE_2D);
                GLfloat no_emit[] = { 0,0,0,1 };
                glMaterialfv(GL_FRONT, GL_EMISSION, no_emit);
            }
        }
        else {
            if (sunExploded) {
                glDisable(GL_LIGHTING);
                glColor3f(0, 0, 0);
                gluSphere(sphereQuad, planets[i].radius, 30, 30);
                glEnable(GL_LIGHTING);
            }
            else {
                glEnable(GL_TEXTURE_2D);
                glBindTexture(GL_TEXTURE_2D, planets[i].tex);
                gluSphere(sphereQuad, planets[i].radius, 30, 30);
                glDisable(GL_TEXTURE_2D);
            }
        }

        drawLabel(planets[i].name, planets[i].radius + 0.1f, 0.2f, 0);

        // 月
        if (strcmp(planets[i].name, "Earth") == 0) {
            glPushMatrix();
            glRotated(day, 0, 1, 0);
            glTranslated(0.5, 0, 0);

            if (sunExploded) {
                glDisable(GL_LIGHTING);
                glColor3f(0, 0, 0);
                gluSphere(sphereQuad, 0.08f, 20, 20);
                glEnable(GL_LIGHTING);
            }
            else {
                glEnable(GL_TEXTURE_2D);
                glBindTexture(GL_TEXTURE_2D, texMoon);
                gluSphere(sphereQuad, 0.08f, 20, 20);
                glDisable(GL_TEXTURE_2D);
            }

            glPopMatrix();
        }

        glPopMatrix();
    }


    // はやぶさ1
    glPushMatrix();
    glRotated(year * 2.4, 0, 1, 0);
    glTranslated(3.6, 0.6, 0.1);
    if (sunExploded) {
        glDisable(GL_LIGHTING);
        glColor3f(0, 0, 0);
        glutSolidCube(0.1); // はやぶさ影（仮に黒い立方体）
        glEnable(GL_LIGHTING);
    }
    else {
        mqoCallModel(hayabusa_model);
    }
    drawLabel("Hayabusa", 0.1f, 0.2f, 0.0f);

    glPopMatrix();

    // はやぶさ2
    glPushMatrix();
    glRotated(year * 2.0, 0, 1, 0);
    glTranslated(4.0, 0.3, -0.2);
    if (sunExploded) {
        glDisable(GL_LIGHTING);
        glColor3f(0, 0, 0);
        glutSolidCube(0.1); // はやぶさ2影
        glEnable(GL_LIGHTING);
    }
    else {
        mqoCallModel(hayabusa2_model);
    }
    drawLabel("Hayabusa2", 0.1f, 0.2f, 0.0f);
    glPopMatrix();


    glutSwapBuffers();
}
void myTimer(int v) {
    glutTimerFunc(50, myTimer, 1);
    year++;
    day += 5;

    if (sunExploded) {
        for (int i = 0; i < MAX_PARTICLES; i++) {
            if (particles[i].life > 0) {
                particles[i].x += particles[i].vx;
                particles[i].y += particles[i].vy;
                particles[i].z += particles[i].vz;
                particles[i].life -= 0.02f;
                if (particles[i].life < 0) particles[i].life = 0;
            }
        }
    }

    glutPostRedisplay();
}

void myMenu(int id) {
    viewMode = id;
    if (id == 2) { sunExploded = 1; initParticles(); }
    if (id == 3) { sunExploded = 0; }
}

void myMouse(int b, int s, int x, int y) {
    if (b == GLUT_LEFT_BUTTON && s == GLUT_DOWN) {
        mouseFlag = 1; xStart = x; yStart = y;
    }
    else mouseFlag = 0;
}

void myMotion(int x, int y) {
    if (!mouseFlag) return;
    xAngle += (y - yStart) * 0.5;
    yAngle += (x - xStart) * 0.5;
    xStart = x; yStart = y;
    glutPostRedisplay();
}
void myInit(char* progname) {
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(1000, 1000);
    glutCreateWindow(progname);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glClearColor(0, 0, 0, 1);
    glMatrixMode(GL_PROJECTION);
    gluPerspective(60, 1, 0.1, 100);
    glMatrixMode(GL_MODELVIEW);

    sphereQuad = gluNewQuadric();
    gluQuadricTexture(sphereQuad, GL_TRUE);

    skyQuad = gluNewQuadric();
    gluQuadricTexture(skyQuad, GL_TRUE);
    gluQuadricOrientation(skyQuad, GLU_INSIDE);

    mqoInit();
    hayabusa_model = mqoCreateModel("hayabusa.mqo", 0.0005);
    hayabusa2_model = mqoCreateModel("hayabusa2.mqo", 0.0005);

    texSun = loadTexturePPM("sun.ppm");
    texMercury = loadTexturePPM("mercury.ppm");
    texVenus = loadTexturePPM("venus.ppm");
    texEarth = loadTexturePPM("earth.ppm");
    texMoon = loadTexturePPM("moon.ppm");
    texMars = loadTexturePPM("mars.ppm");
    texJupiter = loadTexturePPM("jupiter.ppm");
    texSaturn = loadTexturePPM("saturn.ppm");
    texUranus = loadTexturePPM("uranus.ppm");
    texNeptune = loadTexturePPM("neptune.ppm");
    texPluto = loadTexturePPM("pluto.ppm");
    texGalaxy = loadTexturePPM("galaxy.ppm");

    glutCreateMenu(myMenu);
    glutAddMenuEntry("Free View", 0);
    glutAddMenuEntry("Sun View (360 camera)", 1);
    glutAddMenuEntry("Sun Explosion", 2);
    glutAddMenuEntry("Sun Revival", 3);
    glutAttachMenu(GLUT_RIGHT_BUTTON);
}
void myKeyboard(unsigned char key, int x, int y) {
    if (key == 13 || key == 'q' || key == 'Q') {
        exit(0);
    }
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    myInit(argv[0]);
    glutDisplayFunc(myDisplay);
    glutTimerFunc(samplingTime, myTimer, 1);
    glutMouseFunc(myMouse);
    glutMotionFunc(myMotion);
    glutKeyboardFunc(myKeyboard);
    glutMainLoop();

    return 0;
}

