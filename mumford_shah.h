#pragma once
#include "global.h"


//- returns the preprocessed image ie mumford_shah approximation
bitmap_img mumford_shah_preprocessing(bitmap_img* f, float alpha, float lambda, float epsilon) {
    float tau = 0.25f, sigma = 0.5f;

    bitmap_img u = copy_bitmap_img(f);
    bitmap_img u_bar = copy_bitmap_img(f);
    bitmap_img prev_u = copy_bitmap_img(&u);

    gradient_field grad_of_u_bar, p, p_tild;

    grad_of_u_bar.data = malloc(sizeof(gradient_on_px) * NB_PX);
    p.data = malloc(sizeof(gradient_on_px) * NB_PX);
    p_tild.data = malloc(sizeof(gradient_on_px) * NB_PX);

    for (int i = 0; i < NB_PX; ++i) {
        p.data[i] =      NULL_GRAD;
        p_tild.data[i] = NULL_GRAD;
    }
    int iteration = 0;
    while(true) {
        //prev_u takes the data of u, performed by swapping pointers
        Color* temp = u.px_colors;
        u.px_colors = prev_u.px_colors;
        prev_u.px_colors = temp;

        //Dual ascent in p
        get_gradient_field(&u_bar, &grad_of_u_bar);
        for (int i = 0; i < NB_PX; ++i) {
            p_tild.data[i] = add_g(p.data[i], multiply_g(sigma, grad_of_u_bar.data[i]));
        }
        for (int i = 0; i < NB_PX; ++i) {
            if (gradient_magnitude_squared(p_tild.data[i]) <= lambda*sigma*(sigma + 2*alpha)/alpha) {
                p.data[i] = multiply_g((2*alpha)/(sigma + 2*alpha), p_tild.data[i]);
            } else {
                p.data[i] = NULL_GRAD;
            }   
        }

        //Primal descent in u
        for (int i = 0; i < HEIGHT; ++i) {
            for (int j = 0; j < WIDTH; ++j) {
                int idx = i * WIDTH + j;
                Color_dif div = get_divergence(&p, i, j);
                Color u_tild_on_p = (Color){prev_u.px_colors[idx].L  + tau*div.L_dif, 
                                            prev_u.px_colors[idx].a + tau*div.a_dif,
                                            prev_u.px_colors[idx].b + tau*div.b_dif };

                u.px_colors[idx].L =   (u_tild_on_p.L   + 2*tau*f->px_colors[idx].L)   / (1 + 2*tau);
                u.px_colors[idx].a = (u_tild_on_p.a + 2*tau*f->px_colors[idx].a) / (1 + 2*tau);
                u.px_colors[idx].b = (u_tild_on_p.b  + 2*tau*f->px_colors[idx].b) / (1 + 2*tau);
            }
        }

        //Extrapolation step
        float theta = 1.f / (sqrtf(1 + 4*tau));
        tau = theta*tau;
        sigma = sigma / theta;
        for (int i = 0; i < NB_PX; ++i) {
            u_bar.px_colors[i].L = u.px_colors[i].L + theta*(u.px_colors[i].L - prev_u.px_colors[i].L);
            u_bar.px_colors[i].a = u.px_colors[i].a + theta*(u.px_colors[i].a - prev_u.px_colors[i].a);
            u_bar.px_colors[i].b = u.px_colors[i].b + theta*(u.px_colors[i].b - prev_u.px_colors[i].b);
        }
        if (iteration % 8 == 0) {
            float dist = image_distance(&u, &prev_u);
            printf("iteration: %d dist: %f, tau: %f, sigma : %f", iteration, dist, tau, sigma);
            if (dist < epsilon) {
                printf("  stopping\n");

                free(grad_of_u_bar.data);
                free(u_bar.px_colors);
                free(prev_u.px_colors);
                free(p.data);
                free(p_tild.data);
                break;
            }
            printf("\n");
        }

        ++iteration;
    }
    
    return u;
}

// gradient_line mumford_shah_1D(gradient_line* f, int length, float alpha, float lambda, float epsilon) {
//     float tau = 0.25f, sigma = 0.5f;

//     gradient_line u = copy_gradient_line(f, length);
//     gradient_line u_bar = copy_gradient_line(f, length);
//     gradient_line prev_u = copy_gradient_line(&u, length);

//     gradient_line grad_of_u_bar, p, p_tild;

//     grad_of_u_bar.data = malloc(sizeof(gradient_on_px) * NB_PX);
//     p.data = malloc(sizeof(gradient_on_px) * NB_PX);
//     p_tild.data = malloc(sizeof(gradient_on_px) * NB_PX);

//     for (int i = 0; i < NB_PX; ++i) {
//         p.data[i] =      (Color_dif){0.f, 0.f, 0.f};
//         p_tild.data[i] = (Color_dif){0.f, 0.f, 0.f};
//     }
//     int iteration = 0;
//     while(true) {
//         //prev_u takes the data of u, performed by swapping pointers
//         Color_dif* temp = u.data;
//         u.data = prev_u.data;
//         prev_u.data = temp;

//         //Dual ascent in p
//         get_gradient_line_of_grad(length, &u_bar, &grad_of_u_bar);
//         for (int i = 0; i < NB_PX; ++i) {
//             p_tild.data[i] = add_color_dif(p.data[i], multiply_color_dif(sigma, grad_of_u_bar.data[i]));
//         }
//         for (int i = 0; i < NB_PX; ++i) {
//             if (color_dif_magnitude_squared(p_tild.data[i]) <= lambda*sigma*(sigma + 2*alpha)/alpha) {
//                 p.data[i] = multiply_color_dif((2*alpha)/(sigma + 2*alpha), p_tild.data[i]);
//             } else {
//                 p.data[i] = (Color_dif){0.f, 0.f, 0.f};
//             }   
//         }

//         //Primal descent in u
//         for (int i = 0; i < length; ++i) {
//                 Color_dif div = get_divergence_1D(&p, i);
//                 Color_dif u_tild_on_p = (Color_dif){prev_u.data[i].L_dif  + tau*div.L_dif, 
//                                                     prev_u.data[i].a_dif + tau*div.a_dif,
//                                                     prev_u.data[i].b_dif + tau*div.b_dif };

//                 u.data[i].L_dif = (u_tild_on_p.L_dif   + 2*tau*f->data[i].L_dif)   / (1 + 2*tau);
//                 u.data[i].a_dif = (u_tild_on_p.a_dif + 2*tau*f->data[i].a_dif) / (1 + 2*tau);
//                 u.data[i].b_dif = (u_tild_on_p.b_dif  + 2*tau*f->data[i].b_dif) / (1 + 2*tau);
//         }

//         //Extrapolation step
//         float theta = 1.f / (sqrtf(1 + 4*tau));
//         tau = theta*tau;
//         sigma = sigma / theta;
//         for (int i = 0; i < length; ++i) {
//             u_bar.data[i].L_dif = u.data[i].L_dif + theta*(u.data[i].L_dif - prev_u.data[i].L_dif);
//             u_bar.data[i].a_dif = u.data[i].a_dif + theta*(u.data[i].a_dif - prev_u.data[i].a_dif);
//             u_bar.data[i].b_dif = u.data[i].b_dif + theta*(u.data[i].b_dif - prev_u.data[i].b_dif);
//         }
//         if (iteration % 8 == 0) {
//             float dist = gradient_line_distance(length, &u, &prev_u);
//             printf("iteration: %d dist: %f, tau: %f, sigma : %f\n", iteration, dist, tau, sigma);
//             if (dist < epsilon) {
//                // printf("  stopping\n");

//                 free(grad_of_u_bar.data);
//                 free(u_bar.data);
//                 free(prev_u.data);
//                 free(p.data);
//                 free(p_tild.data);
//                 break;
//             }
//             //printf("\n");
//         }

//         ++iteration;
//     }
    
//     return u;
// }

