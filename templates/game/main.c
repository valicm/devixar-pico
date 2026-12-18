// Star Catcher — catch the stars, dodge the rocks!
// Made with Byte Quest. Runs in the simulator and on a real Raspberry Pi Pico.
#include "kidpico.h"

#define BASKET_W 16
#define BASKET_Y 58
#define NUM_STARS 4
#define NUM_ROCKS 2

typedef struct {
    int x;
    int y;
    int speed;
} Faller;

int basket_x = 56;
int score = 0;
int lives = 3;
int best = 0;
Faller stars[NUM_STARS];
Faller rocks[NUM_ROCKS];

void draw_star(int x, int y) {
    display_pixel(x + 2, y, true);
    display_rect(x + 1, y + 1, 3, 3, true);
    display_rect(x, y + 2, 5, 1, true);
    display_pixel(x + 1, y + 4, true);
    display_pixel(x + 3, y + 4, true);
}

void draw_rock(int x, int y) {
    display_circle(x + 2, y + 2, 2, true);
    display_pixel(x + 2, y + 2, false);
}

void respawn(Faller *f) {
    f->x = rand() % (SCREEN_W - 5);
    f->y = -(rand() % 40) - 5;
    f->speed = 1 + rand() % 2 + score / 10;
}

bool caught(Faller *f) {
    return f->y + 5 >= BASKET_Y && f->y <= BASKET_Y + 4 &&
           f->x + 5 >= basket_x && f->x <= basket_x + BASKET_W;
}

void new_game(void) {
    score = 0;
    lives = 3;
    basket_x = 56;
    for (int i = 0; i < NUM_STARS; i++) respawn(&stars[i]);
    for (int i = 0; i < NUM_ROCKS; i++) respawn(&rocks[i]);
}

int main() {
    kid_init();

    // title screen: wait for A
    while (!button_pressed(BTN_A)) {
        display_clear();
        display_text_big(4, 6, "STAR");
        display_text_big(4, 24, "CATCHER");
        draw_star(110, 10);
        draw_star(100, 30);
        display_text(4, 50, "PRESS A");
        display_show();
    }
    new_game();

    while (true) {
        // 1. INPUT
        if (button_down(BTN_LEFT))  basket_x -= 3;
        if (button_down(BTN_RIGHT)) basket_x += 3;
        if (basket_x < 0) basket_x = 0;
        if (basket_x > SCREEN_W - BASKET_W) basket_x = SCREEN_W - BASKET_W;

        // 2. UPDATE
        for (int i = 0; i < NUM_STARS; i++) {
            stars[i].y += stars[i].speed;
            if (caught(&stars[i])) {
                score++;
                buzzer_tone(1200, 20);
                respawn(&stars[i]);
            } else if (stars[i].y > SCREEN_H) {
                respawn(&stars[i]);
            }
        }
        for (int i = 0; i < NUM_ROCKS; i++) {
            rocks[i].y += rocks[i].speed;
            if (caught(&rocks[i])) {
                lives--;
                buzzer_tone(150, 120);
                respawn(&rocks[i]);
            } else if (rocks[i].y > SCREEN_H) {
                respawn(&rocks[i]);
            }
        }

        // 3. DRAW
        display_clear();
        for (int i = 0; i < NUM_STARS; i++) draw_star(stars[i].x, stars[i].y);
        for (int i = 0; i < NUM_ROCKS; i++) draw_rock(rocks[i].x, rocks[i].y);
        display_rect(basket_x, BASKET_Y, BASKET_W, 4, true);
        display_text(0, 0, "SCORE");
        display_number(36, 0, score);
        for (int i = 0; i < lives; i++) display_rect(SCREEN_W - 6 - i * 7, 1, 5, 5, true);
        display_show();

        // 4. GAME OVER?
        if (lives <= 0) {
            if (score > best) best = score;
            buzzer_tone(300, 150);
            buzzer_tone(200, 150);
            buzzer_tone(120, 300);
            while (!button_pressed(BTN_A)) {
                display_clear();
                display_text_big(10, 6, "GAME OVER");
                display_text(10, 32, "SCORE");
                display_number(50, 32, score);
                display_text(10, 42, "BEST");
                display_number(50, 42, best);
                display_text(10, 54, "PRESS A");
                display_show();
            }
            new_game();
        }
        sleep_ms(20);
    }
}
