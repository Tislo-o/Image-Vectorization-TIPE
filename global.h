#pragma once
#include <stdlib.h>
#include <math.h>
#include <stdint.h> 
#include <stdbool.h>
#include "vector.h"


typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

u32 WIDTH, HEIGHT;
u32 NB_PX; //WIDTH * HEIGHT

typedef struct  {
    s8 x, y;
}s8_tuple;

#define NO_PX UINT32_MAX
typedef u32 Pixel;
typedef struct{
    u16 x, y;
}Vertex; //sommet



typedef enum{
    TOP = 0,
    RIGHT = 1,
    BOTTOM = 2,
    LEFT = 3,
    ENUM_END
}Straight_Dir;
const s8_tuple straight_dir[] = { //décalages x/y pour passer de pixel à pixel ou de sommet à sommet
    {0,-1},{1,0},{0,1},{-1,0}
};

typedef enum{
    TOP_RIGHT = 0,
    BOTTOM_RIGHT = 1,
    BOTTOM_LEFT = 2,
    TOP_LEFT = 3,
    ERROR = 4
}Angled_Dir;
const s8_tuple dir_VToP[] = { //décalages x/y pour passer de sommet à pixel
    {0,-1},{0,0},{-1,0},{-1,-1}
};
const s8_tuple dir_PToV[] = { //décalages x/y pour passer de pixel à sommet
    {1,0},{1,1},{0,1},{0,0}
};
//convertit 2 directions "droites" d1 et d2 en une direction en biais valant straights_to_angled[d1*4 + d2]
const Angled_Dir straights_to_angled[16] = {
    ERROR, TOP_RIGHT, ERROR, TOP_LEFT,       //(TOP, TOP) (TOP, RIGHT) (TOP, BOTTOM) (TOP, LEFT)
    TOP_RIGHT, ERROR, BOTTOM_RIGHT, ERROR,   //(RIGHT, TOP) (RIGHT, RIGHT) (RIGHT, BOTTOM) (RIGHT, LEFT)
    ERROR, BOTTOM_RIGHT, ERROR, BOTTOM_LEFT, //(BOTTOM, TOP) (BOTTOM, RIGHT) (BOTTOM, BOTTOM) (BOTTOM, LEFT)
    TOP_LEFT,  ERROR, BOTTOM_LEFT, ERROR,     //(LEFT, TOP) (LEFT, RIGHT) (LEFT, BOTTOM) (LEFT, LEFT)
};

//Si le pixel voisin du pixel src est hors de l'image, retourne false
//Sinon retourne true et met dans *dst le pixel correspondant
bool PtoP_neighbour(Pixel src, Pixel* dst, Straight_Dir d) {
    u16 x = src % WIDTH;
    u16 y = src / WIDTH;
    int nx = x + straight_dir[d].x;
    int ny = y + straight_dir[d].y;
    if (nx < 0 || nx >= WIDTH || ny < 0 || ny >= HEIGHT) return false;
    *dst = ny * WIDTH + nx;
    return true;
}
//Un sommet voisin d'un pixel est toujours dans l'image
//Met dans dst le sommet correspondant
void PtoV_neighbour(Pixel src, Vertex* dst, Angled_Dir d) {
    u16 x = src % WIDTH;
    u16 y = src / WIDTH;
    int nx = x + dir_PToV[d].x;
    int ny = y + dir_PToV[d].y;
    assert(nx >= 0 && nx < WIDTH+1 && ny >= 0 && ny < HEIGHT+1 && "Ce cas est impossible avec un pixel dans l'image");
    dst->x = nx;
    dst->y = ny;
}
//Si le pixel voisin du sommet src est hors de l'image, retourne false
//Sinon retourne true et met dans *dst le pixel correspondant
bool VtoP_neighbour(Vertex src, Pixel* dst, Angled_Dir d) {
    int nx = src.x + dir_VToP[d].x;
    int ny = src.y + dir_VToP[d].y;
    if (nx < 0 || nx >= WIDTH || ny < 0 || ny >= HEIGHT) return false;
    *dst = ny * WIDTH + nx;
    return true;
}
//Si le sommet voisin du sommet src est hors de l'image, retourne false
//Sinon retourne true et met dans *dst le sommet correspondant
bool VtoV_neighbour(Vertex src, Vertex* dst, Straight_Dir d) {
    int nx = src.x + straight_dir[d].x;
    int ny = src.y + straight_dir[d].y;
    if (nx < 0 || nx >= WIDTH+1 || ny < 0 || ny >= HEIGHT+1) return false;
    dst->x = nx;
    dst->y = ny;
    return true;
}





typedef struct{
    float L, a, b;
}Color;


//image bitmap à 3 composantes (L, a, b) dans l'espace des couleurs CIELAB 
//L est entre 0 et 100, a et b sont entre -128 et 127
typedef struct{
    Color* px_colors;
}bitmap_img;

typedef struct{
    bool* data;
}pixel_set;


bitmap_img copy_bitmap_img(bitmap_img* img) {
    bitmap_img new;
    int bytes_needed = sizeof(Color)*NB_PX;
    new.px_colors = malloc(bytes_needed);
    memcpy(new.px_colors, img->px_colors, bytes_needed);
    return new;
}

//represents the difference between 2 colors
typedef struct {
    float L_dif, a_dif, b_dif;
}Color_dif;

//returns the color difference between c1 and c2
Color_dif color_dif_between(Color c1, Color c2) {
    return (Color_dif){(float)c1.L - c2.L, (float)c1.a - c2.a, (float)c1.b - c2.b};
}

//returns the color difference between 2 color differences c1 and c2
Color_dif color_dif_of_dif_between(Color_dif c1, Color_dif c2) {
    return (Color_dif){(float)c1.L_dif - c2.L_dif, (float)c1.a_dif - c2.a_dif, (float)c1.b_dif - c2.b_dif};
}

//renvoie la distance 
float color_dif_magnitude_squared(Color_dif cd) {
    // return (2.f + cd.L_average/256.f)*cd.L_dif*cd.L_dif 
    //         + 4.f*cd.a_dif*cd.a_dif 
    //         + (2.f + (255.f - cd.L_average) / 256.f)*cd.b_dif*cd.b_dif;
     return (cd.b_dif*cd.b_dif + cd.L_dif*cd.L_dif + cd.a_dif*cd.a_dif);
} 


typedef struct {
    Color_dif x, y;
}gradient_on_px;

const gradient_on_px NULL_GRAD = (gradient_on_px){(Color_dif){0, 0, 0}, (Color_dif){0, 0, 0}};
//return the addition of 2 "gradient_on_px": g1 + g2
gradient_on_px add_g(gradient_on_px g1, gradient_on_px g2) {
    return (gradient_on_px) {(Color_dif){g1.x.L_dif  + g2.x.L_dif,  g1.x.a_dif   + g2.x.a_dif, 
                                         g1.x.b_dif + g2.x.b_dif},
                             (Color_dif){g1.y.L_dif  + g2.y.L_dif,  g1.y.a_dif   + g2.y.a_dif, 
                                         g1.y.b_dif + g2.y.b_dif}};                     
}

//return the scalar multiplication of a with the gradient_on_px g: a.x
gradient_on_px multiply_g(float a, gradient_on_px g) {
    return (gradient_on_px) {(Color_dif){a*g.x.L_dif,  a*g.x.a_dif  , 
                                         a*g.x.b_dif},
                             (Color_dif){a*g.y.L_dif,  a*g.y.a_dif, 
                                         a*g.y.b_dif}};                     
}

float gradient_magnitude_squared(gradient_on_px gpx) {
    return color_dif_magnitude_squared(gpx.x) + color_dif_magnitude_squared(gpx.y);
}

typedef struct {
    gradient_on_px* data;
}gradient_field;

//return the divergence of the pixel (i, j)
Color_dif get_divergence(gradient_field* g, int i, int j) {
    Color_dif res = (Color_dif){0, 0, 0};
    int idx = i * WIDTH + j;
    if (j >= 1) {
        res.L_dif += g->data[idx].x.L_dif - g->data[idx-1].x.L_dif;
        res.a_dif += g->data[idx].x.a_dif - g->data[idx-1].x.a_dif;
        res.b_dif += g->data[idx].x.b_dif - g->data[idx-1].x.b_dif;
    } else {
        res.L_dif += g->data[idx].x.L_dif;
        res.a_dif += g->data[idx].x.a_dif;
        res.b_dif += g->data[idx].x.b_dif;
    }
    if (i >= 1) {
        res.L_dif += g->data[idx].y.L_dif - g->data[idx-WIDTH].y.L_dif;
        res.a_dif += g->data[idx].y.a_dif - g->data[idx-WIDTH].y.a_dif;
        res.b_dif += g->data[idx].y.b_dif - g->data[idx-WIDTH].y.b_dif;
    } else {
        res.L_dif += g->data[idx].y.L_dif;
        res.a_dif += g->data[idx].y.a_dif;
        res.b_dif += g->data[idx].y.b_dif;
    }
    return res;
}

//returns in g (where g.data points to allocated memory) the gradient field associated with the bitmap_img* img
void get_gradient_field(bitmap_img* img, gradient_field* g) {
    for (int i = 0; i < HEIGHT; ++i) {
        for (int j = 0; j < WIDTH; ++j) {
            int idx = i * WIDTH + j;

            if (j + 1 < WIDTH) {
                g->data[idx].x =
                color_dif_between(img->px_colors[idx + 1], img->px_colors[idx]);
            } else {
                g->data[idx].x = (Color_dif){0};
            }

            if (i + 1 < HEIGHT) {
                g->data[idx].y =
                    color_dif_between(img->px_colors[idx + WIDTH], img->px_colors[idx]);
                } else {
                g->data[idx].y = (Color_dif){0};
            }
        }
    }
}
//a and b must have NB_PX pixels
float image_distance(bitmap_img* a, bitmap_img* b) {
    float total = 0.f;
    for (int i = 0; i < NB_PX; ++i) {
        total += sqrtf(color_dif_magnitude_squared(color_dif_between(a->px_colors[i], b->px_colors[i])));
    }
    return total /= (float)NB_PX;
}


#define DISCONTINUITY_PX UINT32_MAX
typedef struct {
    u32* segID_of_px; //segment ID for each pixel
    int nb_segments; //number of segments
    Color* color_of_segment; //color of each segment
    Pixel* upper_px_of_segment;
    vec** px_of_segment; //vec* of px for each segment, the first px of px_of_segment[i] should be min{x belongs to segment i}
}segmentation;
