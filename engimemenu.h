#ifndef ENGIMEMENU_H
#define ENGIMEMENU_H

#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include <SDL2/SDL_mixer.h>

#define SCREEN_WIDTH 1280
#define SCREEN_HEIGHT 720
#define MAX_QUESTIONS 32
#define ROUND_SIZE 3

typedef struct
{
    char question[256];
    char answers[3][128];
    int correct;
    int dejaVu;
} Question;

typedef struct
{
    SDL_Window* window;
    SDL_Renderer* renderer;

    TTF_Font* font;
    TTF_Font* titleFont;
    TTF_Font* smallFont;

    SDL_Texture* bg;
    SDL_Texture* panel;
    SDL_Texture* btnA;
    SDL_Texture* btnA_h;
    SDL_Texture* btnB;
    SDL_Texture* btnB_h;
    SDL_Texture* btnC;
    SDL_Texture* btnC_h;

    SDL_Texture* quizBtn;
    SDL_Texture* quizBtn_h;
    SDL_Texture* puzzleBtn;
    SDL_Texture* puzzleBtn_h;

    SDL_Texture* heart;
    SDL_Texture* gameOverTex;
    SDL_Texture* survivedTex;

    Mix_Music* quizClickSound;
    Mix_Music* hoverSound;

    int hoverA;
    int hoverB;
    int hoverC;
    int hoverQuiz;
    int hoverPuzzle;

    Question questions[MAX_QUESTIONS];
    int nbQuestions;

    int roundQuestions[ROUND_SIZE];
    int roundIndex;
    int current;

    int correctAnswers;
    int totalAnswered;
    int finished;

    int view;
    int running;

    Uint32 startTime;
    Uint32 timeMax;
    int timeUp;

    int wrongFlash;
    Uint32 wrongFlashStart;

    int score;
    int vies;

    int showHearts;

    float endScale;
    double endAngle;
    Uint32 endAnimStart;

} EnigmeMenu;

SDL_Texture* loadTexture(SDL_Renderer* r, char* path);
int EnigmeMenu_Init(EnigmeMenu* m, SDL_Window* w, SDL_Renderer* r);
void EnigmeMenu_HandleEvent(EnigmeMenu* m, SDL_Event* e);
void EnigmeMenu_Update(EnigmeMenu* m);
void EnigmeMenu_Render(EnigmeMenu* m);
void EnigmeMenu_Cleanup(EnigmeMenu* m);

#endif
