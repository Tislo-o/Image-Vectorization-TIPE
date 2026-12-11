#pragma once
#include "global.h"
#include "mumford_shah.h"

typedef struct {
    float offset;
    Color color;
}gradient_stop;

typedef struct {
    float dx, dy;
    int length;
    int t_min;
    Pixel p_min;       //the pixel with the smallest dᵀp
    vec* stops; //vec of gradient stops (l, c) where each location l verifies 0 <= l < length
}linear_function;


void place_stops(vec* stops, int x1, int x2, Color* rho, int length, float tolerance) {
    float max_err = 0.f;
    int worst = -1;
    for (int i = x1 + 1; i < x2; ++i) {
        float t = (float)(i - x1) / (x2 - x1);
        Color appr = (Color){.L = rho[x1].L * (1.f - t) + rho[x2].L * t, 
                             .a = rho[x1].a * (1.f - t) + rho[x2].a * t, 
                             .b = rho[x1].b * (1.f - t) + rho[x2].b * t};
        float err = color_dif_magnitude_squared(color_dif_between(appr, rho[i]));
        if (err > max_err) {
            max_err = err;
            worst = i;
        }
    }
    if (max_err < tolerance) return;
   // printf("w: %d|", worst);
    place_stops(stops, x1, worst, rho, length, tolerance);

    gradient_stop* s = (gradient_stop*)vec_push(stops);
    s->color = rho[worst];
    s->offset = ((float)worst + 0.5f) * 100.f / (float)length;

    place_stops(stops, worst, x2, rho, length, tolerance);
}


//<linearGradient gradientUnits="userSpaceOnUse" x1="..." y1="..." x2="..." y2="..."> where
//(x1, y1) = p_min                      # the pixel with the smallest dᵀp
//(x2, y2) = p_min + length·d           # walk along d to the other end


linear_function* get_best_linear_function(bitmap_img* img, gradient_field* img_grad, vec* px) {
    linear_function* lf = malloc(sizeof(linear_function));

    //gets angle theta then direction (dx, dy)
    float a = 0.f, b = 0.f, c = 0.f;
    for (int i = 0; i < px->count; ++i) {
        gradient_on_px g = img_grad->data[*(Pixel*)vec_get_element(px, i)];
        float gx_squared = color_dif_magnitude_squared(g.x);
        float gy_squared = color_dif_magnitude_squared(g.y);
        a += gx_squared;
        b += g.x.L_dif*g.y.L_dif + g.x.a_dif*g.y.a_dif + g.x.b_dif*g.y.b_dif;
        c += gy_squared;
    }
    float theta = 0.5f * atan2f(2.f*b, a - c);
    //printf(" theta: %f ", theta);
    lf->dx = cosf(theta);
    lf->dy = sinf(theta);
    //printf("dx: %f, dy: %f\n", lf->dx, lf->dy);
    
    //gets t_min and t_max
    int t_min = INT32_MAX;
    int t_max = INT32_MIN;
    for (int i = 0; i < px->count; ++i) {
        Pixel p = *(Pixel*)vec_get_element(px, i);
        int loc = (int)floorf((p % WIDTH) * lf->dx + (p / WIDTH) * lf->dy);        
        if (loc < t_min) {
            t_min = loc;
            lf->p_min = p;
        }
        if (loc > t_max) t_max = loc;
    }
    lf->t_min = t_min;
    lf->length = t_max - t_min + 1;
    // printf("length: %d, p_min: (%d,%d), p_min + length·d: (%f, %f)\n",  lf->length, lf->p_min % WIDTH, lf->p_min / WIDTH, 
    //     (float)(lf->p_min % WIDTH) + (float)(lf->length * lf->dx), (float)(lf->p_min / WIDTH) + (float)(lf->length * lf->dy));

    Color* tot_color = malloc(sizeof(Color) * lf->length);
    int* nb = malloc(sizeof(int) * lf->length);
    
    //initializes nb and tot_color 
    for (int i = 0; i < lf->length; ++i) {
        nb[i] = 0;
        tot_color[i] = (Color){0.f, 0.f, 0.f};
    }
    //fills nb and tot_color
    for (int i = 0; i < px->count; ++i) {
        Pixel p = *(Pixel*)vec_get_element(px, i);
        int loc = (int)floorf((p % WIDTH) * lf->dx + (p / WIDTH) * lf->dy);        

        nb[loc - t_min]++;
        tot_color[loc - t_min].a += img->px_colors[p].a;
        tot_color[loc - t_min].b += img->px_colors[p].b;
        tot_color[loc - t_min].L += img->px_colors[p].L;
    }
    //constructs rho
    Color* rho = malloc(sizeof(Color) * lf->length);
    for (int i = 0; i < lf->length; ++i) {
        if (nb[i] == 0) {
            printf("ATTENTION nb[%d] == 0 tu dois interpoler :<", i);
        }
        rho[i].a = tot_color[i].a / (float)nb[i];
        rho[i].b = tot_color[i].b / (float)nb[i];
        rho[i].L = tot_color[i].L / (float)nb[i];
       // printf("(%f,%f,%f)", rho.px_colors[i].L, rho.px_colors[i].a, rho.px_colors[i].b);
    }
    free(tot_color);
    free(nb);
    
    lf->stops = empty_vec(sizeof(gradient_stop), NULL);
    gradient_stop* s = vec_push(lf->stops);
    s->color = rho[0];
    s->offset = 0.f;

    place_stops(lf->stops, 0, lf->length-1, rho, lf->length, 10.f);

    s = vec_push(lf->stops);
    s->color = rho[lf->length-1];
    s->offset = 100.f;
    
    free(rho);
    return lf;

}
