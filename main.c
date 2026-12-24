#include "external/stb_image_write.h"
#include "external/stb_image.h"
#include "external/color_conversions.h"

#include <time.h>
#include "segmentation.h"
#include "color_functions.h"
#include "mumford_shah.h"
#include "r_string.h"

//returns a bitmap_img* add modifies the global variables WIDTH, HEIGHT and NB_PX
bitmap_img* get_bitmap_img_from_file(char* filename) {
    bitmap_img* img = malloc(sizeof(bitmap_img));
    int channels;
    u8* stbi_output_data = stbi_load(filename, &WIDTH, &HEIGHT, &channels, 0);
    NB_PX = WIDTH * HEIGHT;
    if (stbi_output_data == NULL) {
        printf("Erreur de chargement.");
        return NULL;
    }
    if (NB_PX > (~((u32)0))) {
        printf("L'image contient trop de pixels.");
        return NULL;
    }
    img->px_colors = malloc(sizeof(Color) * NB_PX);
    for (int i = 0; i < NB_PX; ++i) {
        // img->px_colors[i].L = (float)stbi_output_data[i*channels];
        // img->px_colors[i].a = (float)stbi_output_data[i*channels+1];
        // img->px_colors[i].b = (float)stbi_output_data[i*channels+2];
        convertRGBtoLAB(stbi_output_data[i*channels], stbi_output_data[i*channels+1], stbi_output_data[i*channels+2],
                        &img->px_colors[i].L, &img->px_colors[i].a, &img->px_colors[i].b);
    }
    stbi_image_free(stbi_output_data);
    return img;
}


//- modifies s->segID_of_px such as
//      segID_of_px[x] == DISCONTINUITY_PX <=> x belongs to the discontinuity map, ie (grad u)[x] > lambda/alpha
//      otherwise segID_of_px[x] = i, where i is unique for each x and if segID_of_px[x] = i > 0, there exists 
//      y such as segID_of_px[y] = i-1
//      s->nb_segments = max{segID_of_px[x]+1, x a pixel}
//- modifies (and first allocates) *discontinuity_px in puts in it the discontinuity pixels
void init_segmentation_set_discontinuities(float alpha, float lambda, bitmap_img* ms_result, segmentation* s, vec** discontinuity_px) {
    //construire la segmentation s, initialement constituée d'un segment pour chaque pixel
    gradient_field grad_of_result;
    grad_of_result.data = malloc(NB_PX*sizeof(gradient_on_px));
    get_gradient_field(ms_result, &grad_of_result);
    
    u32 next_segment_ID = 0;
    s->color_of_segment = malloc(NB_PX * sizeof(Color));
    s->px_of_segment = malloc(NB_PX * sizeof(vec));
    s->segID_of_px = malloc(NB_PX * sizeof(u32));
    *discontinuity_px = empty_vec(sizeof(Pixel), NULL);

    for (Pixel i = 0; i < NB_PX; ++i) {
        if (gradient_magnitude_squared(grad_of_result.data[i]) > lambda / alpha) {
            s->segID_of_px[i] = DISCONTINUITY_PX;
            vec_add(*discontinuity_px, &i);
        } else {
            s->segID_of_px[i] = next_segment_ID;
            s->color_of_segment[next_segment_ID] = ms_result->px_colors[i];
            s->px_of_segment[next_segment_ID] = empty_vec(sizeof(Pixel), NULL);
            vec_add(s->px_of_segment[next_segment_ID], &i);
            next_segment_ID++;
        }
    }
    s->nb_segments = next_segment_ID;
    free(grad_of_result.data);
}


//L -> discontinuity pixels
//random color but not L for each segment
//puts in px_buf the colors
void visualize_segementation(segmentation* s, u8* px_buf) {
    u8* color_per_segment = malloc(s->nb_segments * 3 * sizeof(u8));
    for (int i = 0; i < s->nb_segments; ++i) {
        color_per_segment[i*3] = 255;
        color_per_segment[i*3+1] = 0;
        color_per_segment[i*3+2] = 0;
    }
    for (int i = 0; i < NB_PX; ++i) {
        u32 id = s->segID_of_px[i];
        if (id == DISCONTINUITY_PX) {
            px_buf[i*3] = 255;
            px_buf[i*3+1] = 0;
            px_buf[i*3+2] = 0;
        } else {
            if (color_per_segment[id*3] == 255) { //means the segmentation wasn't assigned a color yet
                //printf("NEW COLOR for id: %d i: %d|", id, i);
                color_per_segment[id*3] = rand() % 100;
                color_per_segment[id*3+1] = rand() % 200;
                color_per_segment[id*3+2] = rand() % 200; 
            } 
            px_buf[i*3] = color_per_segment[id*3];
            px_buf[i*3+1] = color_per_segment[id*3+1];
            px_buf[i*3+2] = color_per_segment[id*3+2];
        }
    }
    free(color_per_segment);
}



typedef struct { float err; Pixel px; u32 seg; } Cand;
void heap_push(Cand* h, int* n, Cand c) {
    int i = (*n)++;
    while (i > 0) {
        int p = (i - 1) / 2;
        if (h[p].err <= c.err) break;
        h[i] = h[p];
        i = p;
    }
    h[i] = c;
}
Cand heap_pop(Cand* h, int* n) {
    Cand top = h[0];
    Cand last = h[--(*n)];
    int i = 0;
    while (true) {
        int l = 2 * i + 1;
        if (l >= *n) break;
        int r = l + 1;
        int m = (r < *n && h[r].err < h[l].err) ? r : l;
        if (h[m].err >= last.err) break;
        h[i] = h[m];
        i = m;
    }
    if (*n > 0) h[i] = last;
    return top;
}

// error of pixel px if it were painted with the gradient f
float approx_err(bitmap_img* img, linear_function* f, Pixel px) {
    float t = (px % WIDTH) * f->dx + (px / WIDTH) * f->dy;
    gradient_stop* tab = (gradient_stop*)f->stops->data;
    float target = (t - f->t_min) * 100.f / f->length;
    Color appr;
    if (target < 0.f) {
        appr = tab[0].color;
    } else if (target > 100.f) {
        appr = tab[f->stops->count - 1].color;
    } else {
        int k = 0;
        while (tab[k+1].offset < target) ++k;
        float span = tab[k+1].offset - tab[k].offset;
        float c = span > 0.f ? (target - tab[k].offset) / span : 0.f;
        appr = (Color){.L = tab[k].color.L * (1.f - c) + tab[k+1].color.L * c,
                       .a = tab[k].color.a * (1.f - c) + tab[k+1].color.a * c,
                       .b = tab[k].color.b * (1.f - c) + tab[k+1].color.b * c};
    }
    float err = color_dif_magnitude_squared(color_dif_between(appr, img->px_colors[px]));
    return err; 
}

//WARNING: doesn't update s->px_of_segment (not used afterward)
//probably breaks the invariant that s->upper_px_of_segment[i] > s->upper_px_of_segment[j] <=> i > j
//but doesn't matter because enclaved regions will still appear after their parents
void put_discontinuity_pixels_in_segments(bitmap_img* img, segmentation* s, vec* discontinuities, linear_function** lf) {
    Cand* heap = malloc(sizeof(Cand) * discontinuities->count * ENUM_END);
    int n = 0; //heap size 

    // initial candidates: every (discontinuity px, already-assigned neighbour) pair
    for (int i = 0; i < discontinuities->count; ++i) {
        Pixel px = *(Pixel*)vec_get_element(discontinuities, i);
        for (int d = TOP; d < ENUM_END; ++d) {
            Pixel nei;
            if (PtoP_neighbour(px, &nei, d) && s->segID_of_px[nei] != DISCONTINUITY_PX) {
                u32 seg = s->segID_of_px[nei];
                heap_push(heap, &n, (Cand){approx_err(img, lf[seg], px), px, seg});
            }
        }
    }

    while (n > 0) {
        Cand c = heap_pop(heap, &n);
        if (s->segID_of_px[c.px] != DISCONTINUITY_PX) continue; // already assigned via a better candidate

        s->segID_of_px[c.px] = c.seg;
        if (c.px < s->upper_px_of_segment[c.seg]) s->upper_px_of_segment[c.seg] = c.px;

        // c.px is now assigned: its still-unassigned neighbours get a new candidate
        for (int d = TOP; d < ENUM_END; ++d) {
            Pixel q;
            if (PtoP_neighbour(c.px, &q, d) && s->segID_of_px[q] == DISCONTINUITY_PX) {
                heap_push(heap, &n, (Cand){approx_err(img, lf[c.seg], q), q, c.seg});
            }
        }
    }
    free(heap);
}

r_string* create_path(bitmap_img* img, vec* contour) {
    u32 n_points = contour->count;

    Vertex* v0 = (Vertex*)vec_get_element(contour, 0);
    float x0 = v0->x;
    float y0= v0->y;

    r_string* s = create_r_string("M");

    concat_float(s, x0);
    concat_float(s, y0);
    for (int i = 1; i < n_points; ++i) {
        concat_str(s, " L");
        Vertex* vi = (Vertex*)vec_get_element(contour, i);
        concat_float(s, (float)vi->x);
        concat_float(s, (float)vi->y);
    }

    return s;
}

void create_svg(const char* filename, bitmap_img* img, segmentation* s, linear_function** lf) {
    FILE* f = fopen(filename, "w");
    u16 width, height;
    if (WIDTH > HEIGHT) {
        width = 2000;
        height = (HEIGHT * 2000) / WIDTH;
    } else {
        height = 2000;
        width = (WIDTH * 2000) / HEIGHT;
    }
    //Ecriture du header
    fprintf(f, " <svg xmlns=\"http://www.w3.org/2000/svg\" ");
    fprintf(f, " width=\"%dpx\" height=\"%dpx\" ", width, height);
    fprintf(f, " viewBox=\"0 0 %d %d\"> \n", WIDTH, HEIGHT);

    //Ecriture des dégradés
    for (int i = 0; i < s->nb_segments; ++i) {
        int p_min_x = lf[i]->p_min % WIDTH;
        int p_min_y = lf[i]->p_min / WIDTH;
        fprintf(f, "<linearGradient id=\"g%d\" gradientUnits=\"userSpaceOnUse\" x1=\"%d\" y1=\"%d\" x2=\"%.2f\" y2=\"%.2f\">", 
                i, p_min_x, p_min_y, p_min_x + lf[i]->length * lf[i]->dx,  p_min_y + lf[i]->length * lf[i]->dy);

        for (int j = 0; j < lf[i]->stops->count; ++j) {
           
            gradient_stop g = *(gradient_stop*)vec_get_element(lf[i]->stops, j);
            
            u8 red, green, blue;
            convertLabtoRGB(g.color.L, g.color.a, g.color.b, &red, &green, &blue);
         
            fprintf(f, "<stop offset=\"%.2f%%\" stop-color=\"rgb(%d, %d, %d)\" />", 
                                       g.offset,                red, green, blue);
        }
        fprintf(f, "    </linearGradient>\n\n");
    }
    //Ecritures des points
    for (int i = 0; i < s->nb_segments; ++i) {
        vec* contour = get_contour(s, i);
        r_string* path = create_path(img, contour);

        // u8 red, green, blue;
        // convertLabtoRGB(s->color_of_segment[i].L, s->color_of_segment[i].a, s->color_of_segment[i].b, &red, &green, &blue);

        fprintf(f, "<path d=\"%s\" fill=\"url('#g%d')\"/>\n\n", path->data, i);
        free_r_string(path);
        free_vec(contour);
    }

    fprintf(f, "</svg>");
    fclose(f);
}


int main(int argc, char** argv) {
    if (argc < 3 || argc > 3){
        printf("Donnez (uniquement) en argument le nom de l'image source et le nom de l'image à générer.\n");
        return 1;
    }
    bitmap_img* src = get_bitmap_img_from_file(argv[1]);
    if (src == NULL) return 1;
     
    float alpha, lambda, merging_threshold;
    printf("Donner alpha, lambda et le taux de fusion: ");
    scanf("%f %f %f", &alpha, &lambda, &merging_threshold);
    clock_t start = clock();

    bitmap_img ms_result = mumford_shah_preprocessing(src, alpha, lambda, 0.01f);
    gradient_field ms_result_grad;
    ms_result_grad.data = malloc(sizeof(gradient_on_px) * NB_PX);
    get_gradient_field(&ms_result, &ms_result_grad);
    segmentation s;
    vec* discontinuity_px;
    init_segmentation_set_discontinuities(alpha, lambda, &ms_result, &s, &discontinuity_px);

    
    clock_t end = clock();
    float ms = ((float)(end - start) / CLOCKS_PER_SEC) * 1000;
    printf("Calcul de mumford_shah, %d pixels non de discontinuité: %fms\n", s.nb_segments, ms);


    start = clock();
    merge_by_color_dif(&s, merging_threshold, discontinuity_px);
    end = clock();
    ms = ((float)(end - start) / CLOCKS_PER_SEC) * 1000;
    printf("Fusion en %d régions: %fms\n", s.nb_segments, ms);


    start = clock();
    segmentation* S = final_segmentation(&s, discontinuity_px);
    end = clock();
    ms = ((float)(end - start) / CLOCKS_PER_SEC) * 1000;
    printf("Partition finale en %d régions: %fms\n", S->nb_segments, s.nb_segments, ms);
    // printf("------relation de discontinuité------:\n");
    // for (int i = 0; i < s.nb_segments; ++i) {
    //     printf("%d: ", i);
    //     vec_print_data(gc->constraints[i]);
    // }

    start = clock();
    u8* px_buf = malloc(HEIGHT * WIDTH * sizeof(u8) * 3);
    for (int i = 0; i < HEIGHT * WIDTH; ++i) {
        // px_buf[i*3] = (unsigned char)ms_result.px_colors[i].L;
        // px_buf[i*3+1] = (unsigned char)ms_result.px_colors[i].a;
        // px_buf[i*3+2] = (unsigned char)ms_result.px_colors[i].b;
        convertLabtoRGB(ms_result.px_colors[i].L, ms_result.px_colors[i].a, ms_result.px_colors[i].b,
                        &px_buf[i*3], &px_buf[i*3+1], &px_buf[i*3+2]);
    }
    
    end = clock();
    ms = ((float)(end - start) / CLOCKS_PER_SEC) * 1000;
    printf("conversion en RGB: %fms\n", ms);
    
    start = clock();
    linear_function** lf = malloc(sizeof(linear_function) * S->nb_segments);
    for (int i = 0; i < S->nb_segments; ++i) {
        lf[i] = get_best_linear_function(&ms_result, &ms_result_grad, S->px_of_segment[i]);
    }
    end = clock();
    ms = ((float)(end - start) / CLOCKS_PER_SEC) * 1000;
    printf("calcul des dégradés: %fms\n", ms);

    start = clock();
    put_discontinuity_pixels_in_segments(&ms_result, S, discontinuity_px, lf);
    end = clock();
    ms = ((float)(end - start) / CLOCKS_PER_SEC) * 1000;
    printf("répartition des pixels de discontinuité: %fms\n", ms);

    start = clock();
    char name_buf[100];
    strcpy(name_buf, argv[2]);
    strcat(name_buf, "_mf_result.jpg");
    stbi_write_jpg(name_buf, WIDTH, HEIGHT, 3, px_buf, 100);
    
    strcpy(name_buf, argv[2]);
    strcat(name_buf, "_S0.jpg");
    visualize_segementation(&s, px_buf);
    stbi_write_jpg(name_buf, WIDTH, HEIGHT, 3, px_buf, 100);
    
    strcpy(name_buf, argv[2]);
    strcat(name_buf, "_S.jpg");
    visualize_segementation(S, px_buf);
    stbi_write_jpg(name_buf, WIDTH, HEIGHT, 3, px_buf, 100);
    free(px_buf);
    end = clock();
    ms = ((float)(end - start) / CLOCKS_PER_SEC) * 1000;
    printf("écriture des .jpg: %fms\n", ms);

    start = clock();
    strcpy(name_buf, argv[2]);
    strcat(name_buf, "_vectorized.svg");
    create_svg(name_buf, src, S, lf);
    end = clock();
    ms = ((float)(end - start) / CLOCKS_PER_SEC) * 1000;
    printf("écriture du .svg: %fms\n", ms);



    free(ms_result_grad.data);

    //free lf
    for (int i = 0; i < S->nb_segments; ++i) {
        free_vec(lf[i]->stops);
        free(lf[i]);
    }
    free(lf);
    
    //Free the segmentations s, S and discontinuity_px
    free(s.segID_of_px);
    free(s.color_of_segment);
    for (int i = 0; i < s.nb_segments; ++i) {
        free_vec(s.px_of_segment[i]);
    }
    free(s.px_of_segment);
    
    free(S->segID_of_px);
    free(S->color_of_segment);
    free(S->upper_px_of_segment);
    for (int i = 0; i < S->nb_segments; ++i) {
        free_vec(S->px_of_segment[i]);
    }
    free(S->px_of_segment);
    free(S);
    
    free_vec(discontinuity_px);
    
    
    //Free the images
    free(ms_result.px_colors);
    free(src->px_colors);
    free(src);
    return 0;
}