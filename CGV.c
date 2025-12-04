#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#define WIDTH 600
#define HEIGHT 400

typedef struct { float x, y, z; } Vec3;
Vec3 vadd(Vec3 a, Vec3 b){ return (Vec3){a.x+b.x, a.y+b.y, a.z+b.z}; }
Vec3 vsub(Vec3 a, Vec3 b){ return (Vec3){a.x-b.x, a.y-b.y, a.z-b.z}; }
Vec3 vscale(Vec3 v, float s){ return (Vec3){v.x*s, v.y*s, v.z*s}; }
float vdot(Vec3 a, Vec3 b){ return a.x*b.x + a.y*b.y + a.z*b.z; }
float vlength(Vec3 v){ return sqrtf(vdot(v,v)); }
Vec3 vnormalize(Vec3 v){ float len = vlength(v); return vscale(v, 1.0f/len); }
Vec3 vmul(Vec3 a, Vec3 b){ return (Vec3){a.x*b.x, a.y*b.y, a.z*b.z}; }

typedef struct { Vec3 center; float radius; Vec3 color; } Sphere;
typedef struct { Vec3 origin, direction; } Ray;

typedef struct {
    float t;
    int sphere_id;
    Vec3 point, normal;
} Hit;

float intersect_sphere(Ray ray, Sphere s){
    Vec3 oc = vsub(ray.origin, s.center);
    float a = vdot(ray.direction, ray.direction);
    float b = 2.0f * vdot(oc, ray.direction);
    float c = vdot(oc, oc) - s.radius * s.radius;
    float disc = b*b - 4*a*c;
    if (disc < 0) return -1.0f;
    float sqrtd = sqrtf(disc);
    float t1 = (-b - sqrtd) / (2*a);
    if (t1 > 0.001f) return t1;
    float t2 = (-b + sqrtd) / (2*a);
    if (t2 > 0.001f) return t2;
    return -1.0f;
}

int scene_intersect(Ray ray, Sphere *spheres, int nsphr, Hit *hit) {
    float t_closest = 1e30;
    int hit_id = -1;
    for (int i = 0; i < nsphr; i++) {
        float t = intersect_sphere(ray, spheres[i]);
        if (t > 0 && t < t_closest) {
            t_closest = t;
            hit_id = i;
        }
    }
    if (hit_id >= 0) {
        hit->t = t_closest;
        hit->sphere_id = hit_id;
        hit->point = vadd(ray.origin, vscale(ray.direction, t_closest));
        hit->normal = vnormalize(vsub(hit->point, spheres[hit_id].center));
        return 1;
    }
    return 0;
}

int in_shadow(Vec3 pt, Vec3 light_dir, Sphere *spheres, int nsphr, int curr_id) {
    Ray sray = { vadd(pt, vscale(light_dir, 0.001f)), light_dir };
    for (int i = 0; i < nsphr; i++) {
        if (i == curr_id) continue;
        float t = intersect_sphere(sray, spheres[i]);
        if (t > 0.001f) return 1;
    }
    return 0;
}

void ray_overlay(unsigned char* pixel, int x, int y) {
    // Diagonal overlay lines for visualization
    if ((x%40==y%40) || ((x+y)%150==0)) {
        pixel[0] = 234; pixel[1] = 8+(x%256); pixel[2] = 255-(y%125);
    }
}

int main() {
    FILE *f = fopen("colorful_ray_visualization.ppm", "wb");
    fprintf(f, "P6\n%d %d\n255\n", WIDTH, HEIGHT);

    Vec3 camera_pos = {0, 1, 0};
    float viewport_height = 2.0f, viewport_width = (float)WIDTH/(float)HEIGHT * viewport_height, focal_length = 1.5f;

    // Spheres in the scene
    Sphere spheres[] = {
        {{0, 1, -5}, 1.1f, {220,  20,  60}},    // Red
        {{2.7, 0.9, -7}, 1.2f, { 24, 140, 255}}, // Blue
        {{-2.5, 1.25, -7}, 1.3f, {  54,190, 72}}, // Green
        {{1, 0.7, -3.2},  0.6f, {255, 225,   0}}, // Yellow
        {{-1.3, 0.68, -3}, 0.6f, {255,  80,  190}}, // Pink
        {{0, -333, -5}, 332.0f, {205, 205, 255}} // Floor (large sphere)
    };
    int nsphr = sizeof(spheres)/sizeof(Sphere);

    Vec3 light_dir = vnormalize((Vec3){1.3f, 2, -0.8f});

    // Frame buffer
    unsigned char* img = (unsigned char*)calloc(3*WIDTH*HEIGHT,1);

    for (int y = HEIGHT-1; y >= 0; y--) {
        for (int x = 0; x < WIDTH; x++) {
            float u = (x+0.5f)/WIDTH;
            float v = (y+0.5f)/HEIGHT;
            Vec3 dir = { (u-0.5f)*viewport_width, (v-0.5f)*viewport_height, -focal_length };
            dir = vnormalize(dir);
            Ray ray = {camera_pos, dir};

            Hit hit;
            unsigned char pixel[3];

            if (scene_intersect(ray, spheres, nsphr, &hit)) {
                Vec3 light = vscale(light_dir, -1);
                float diff = fmaxf(0, vdot(hit.normal, light));
                float rainbow = 0.25f + 0.35f * sinf(6*hit.point.x + 8*hit.point.y + 14*hit.point.z);
                float shade = diff * (0.7f+rainbow);

                int shadow = in_shadow(hit.point, vnormalize(light), spheres, nsphr, hit.sphere_id);
                shade *= shadow ? 0.5f : 1.0f;

                Vec3 c = vscale(spheres[hit.sphere_id].color, shade);

                if (diff > 0.98f && !shadow)
                    c = vadd(c, (Vec3){32, 48, 36});

                if ((x%80==10) && (y%80==10))
                    { c.x = 255; c.y = 255; c.z = 255;}

                pixel[0] = (unsigned char)fminf(255.0f,c.x);
                pixel[1] = (unsigned char)fminf(255.0f,c.y);
                pixel[2] = (unsigned char)fminf(255.0f,c.z);
            } else {
                float t = 0.5f * (vnormalize(dir).y + 1.0f);
                float r = (1.0f-t)*70 + t*240, g = (1.0f-t)*25 + t*205, b = (1.0f-t)*88 + t*250;
                r += (32 * sinf(x*0.04f));
                g += (55 * sinf(x*0.08f + 1.5f));
                b += (56 * sinf(x*0.13f + y*0.02f));
                pixel[0]=(unsigned char)fminf(255.0f,r); pixel[1]=(unsigned char)fminf(255.0f,g); pixel[2]=(unsigned char)fminf(255.0f,b);
            }
            ray_overlay(pixel, x, y);
            img[3*(y*WIDTH+x)+0]=pixel[0];
            img[3*(y*WIDTH+x)+1]=pixel[1];
            img[3*(y*WIDTH+x)+2]=pixel[2];
        }
    }
    fwrite(img, 1, 3*WIDTH*HEIGHT, f);
    fclose(f);
    free(img);
    printf("Rendering complete: colorful_ray_visualization.ppm created.\n");
    return 0;
}
