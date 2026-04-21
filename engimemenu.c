#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include "engimemenu.h"

SDL_Texture* loadTexture(SDL_Renderer* r, char* path)
{
    SDL_Surface* s = IMG_Load(path);
    SDL_Texture* t;

    if (!s)
    {
        printf("Missing image: %s | %s\n", path, IMG_GetError());
        return NULL;
    }

    t = SDL_CreateTextureFromSurface(r, s);
    SDL_FreeSurface(s);

    if (!t)
    {
        printf("Texture failed: %s | %s\n", path, SDL_GetError());
        return NULL;
    }

    return t;
}

int EnigmeMenu_Init(EnigmeMenu* m, SDL_Window* w, SDL_Renderer* r)
{
    FILE* f;
    char line[1024];
    int i;

    srand((unsigned int)time(NULL));
    memset(m, 0, sizeof(*m));

    m->window = w;
    m->renderer = r;

    m->font = TTF_OpenFont("assets/arial.ttf", 26);
    m->titleFont = TTF_OpenFont("assets/arial.ttf", 40);
    m->smallFont = TTF_OpenFont("assets/arial.ttf", 20);

    if (!m->font || !m->titleFont || !m->smallFont)
    {
        printf("Font load failed: %s\n", TTF_GetError());
        return 0;
    }

    m->bg = loadTexture(r, "assets/background_game.png");
    m->btnA = loadTexture(r, "assets/btn_a.png");
    m->btnA_h = loadTexture(r, "assets/btn_a_h.png");
    m->btnB = loadTexture(r, "assets/btn_b.png");
    m->btnB_h = loadTexture(r, "assets/btn_b_h.png");
    m->btnC = loadTexture(r, "assets/btn_c.png");
    m->btnC_h = loadTexture(r, "assets/btn_c_h.png");

    m->quizBtn = loadTexture(r, "assets/quiz.png");
    m->quizBtn_h = loadTexture(r, "assets/quiz_h.png");
    m->puzzleBtn = loadTexture(r, "assets/puzzle.png");
    m->puzzleBtn_h = loadTexture(r, "assets/puzzle_h.png");

    m->panel = loadTexture(r, "assets/panel.png");
    m->heart = loadTexture(r, "assets/heart.png");
    m->gameOverTex = loadTexture(r, "assets/GAME OVER.png");
    m->survivedTex = loadTexture(r, "assets/YOUSERV.png");

    m->quizClickSound = Mix_LoadMUS("assets/quiz_music.mp3");
    m->hoverSound = Mix_LoadMUS("assets/quiz_music.mp3");

    if (!m->quizClickSound)
        printf("quiz_music.mp3 not loaded for click: %s\n", Mix_GetError());
    if (!m->hoverSound)
        printf("quiz_music.mp3 not loaded for hover: %s\n", Mix_GetError());

    Mix_VolumeMusic(MIX_MAX_VOLUME / 2);

    m->view = 0;
    m->running = 1;
    m->timeMax = 20000;

    m->nbQuestions = 0;
    f = fopen("assets/questions.txt", "r");
    if (!f)
    {
        printf("Cannot open assets/questions.txt\n");
        return 0;
    }

    while (fgets(line, sizeof(line), f) && m->nbQuestions < MAX_QUESTIONS)
    {
        Question* q = &m->questions[m->nbQuestions];
        int readCount;

        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0')
            continue;

        readCount = sscanf(line,
                           "%255[^?]?%127[^.].%127[^.].%127[^.].%d",
                           q->question,
                           q->answers[0],
                           q->answers[1],
                           q->answers[2],
                           &q->correct);

        if (readCount == 5 && q->correct >= 0 && q->correct <= 2)
        {
            q->dejaVu = 0;
            m->nbQuestions++;
        }
    }
    fclose(f);

    if (m->nbQuestions < ROUND_SIZE)
    {
        printf("Need at least %d questions in assets/questions.txt\n", ROUND_SIZE);
        return 0;
    }

    m->correctAnswers = 0;
    m->totalAnswered = 0;
    m->finished = 0;
    m->score = 0;
    m->vies = 3;
    m->timeUp = 0;
    m->wrongFlash = 0;
    m->showHearts = 0;
    m->endScale = 1.0f;
    m->endAngle = 0.0;
    m->endAnimStart = 0;

    for (i = 0; i < m->nbQuestions; i++)
        m->questions[i].dejaVu = 0;

    for (i = 0; i < ROUND_SIZE; i++)
    {
        int q, ok;

        do
        {
            ok = 1;
            q = rand() % m->nbQuestions;

            for (int j = 0; j < i; j++)
            {
                if (m->roundQuestions[j] == q)
                {
                    ok = 0;
                    break;
                }
            }
        } while (!ok);

        m->roundQuestions[i] = q;
        m->questions[q].dejaVu = 1;

        for (int k = 0; k < 8; k++)
        {
            int a = rand() % 3;
            int b = rand() % 3;

            if (a != b)
            {
                char tmp[128];
                int oldCorrect = m->questions[q].correct;

                strcpy(tmp, m->questions[q].answers[a]);
                strcpy(m->questions[q].answers[a], m->questions[q].answers[b]);
                strcpy(m->questions[q].answers[b], tmp);

                if (oldCorrect == a)
                    m->questions[q].correct = b;
                else if (oldCorrect == b)
                    m->questions[q].correct = a;
            }
        }
    }

    m->roundIndex = 0;
    m->current = m->roundQuestions[0];
    m->startTime = SDL_GetTicks();

    return 1;
}

void EnigmeMenu_HandleEvent(EnigmeMenu* m, SDL_Event* e)
{
    SDL_Rect quizRect   = { 470, 240, 340, 95 };
    SDL_Rect puzzleRect = { 470, 360, 340, 95 };
    SDL_Rect aRect      = { 390, 332, 95, 50 };
    SDL_Rect bRect      = { 390, 420, 95, 50 };
    SDL_Rect cRect      = { 390, 508, 95, 50 };
    int ans = -1;

    if (e->type == SDL_QUIT)
    {
        m->running = 0;
        return;
    }

    if (e->type == SDL_MOUSEMOTION)
    {
        int x = e->motion.x;
        int y = e->motion.y;

        int oldHoverQuiz = m->hoverQuiz;
        int oldHoverPuzzle = m->hoverPuzzle;
        int oldHoverA = m->hoverA;
        int oldHoverB = m->hoverB;
        int oldHoverC = m->hoverC;

        m->hoverQuiz = (m->view == 0) ? (x >= quizRect.x && x <= quizRect.x + quizRect.w &&
                                         y >= quizRect.y && y <= quizRect.y + quizRect.h) : 0;

        m->hoverPuzzle = (m->view == 0) ? (x >= puzzleRect.x && x <= puzzleRect.x + puzzleRect.w &&
                                           y >= puzzleRect.y && y <= puzzleRect.y + puzzleRect.h) : 0;

        m->hoverA = (m->view == 1 && !m->finished) ? (x >= aRect.x && x <= aRect.x + aRect.w &&
                                                      y >= aRect.y && y <= aRect.y + aRect.h) : 0;

        m->hoverB = (m->view == 1 && !m->finished) ? (x >= bRect.x && x <= bRect.x + bRect.w &&
                                                      y >= bRect.y && y <= bRect.y + bRect.h) : 0;

        m->hoverC = (m->view == 1 && !m->finished) ? (x >= cRect.x && x <= cRect.x + cRect.w &&
                                                      y >= cRect.y && y <= cRect.y + cRect.h) : 0;

        if ((oldHoverQuiz == 0 && m->hoverQuiz == 1) ||
            (oldHoverPuzzle == 0 && m->hoverPuzzle == 1) ||
            (oldHoverA == 0 && m->hoverA == 1) ||
            (oldHoverB == 0 && m->hoverB == 1) ||
            (oldHoverC == 0 && m->hoverC == 1))
        {
            if (m->hoverSound)
            {
                Mix_HaltMusic();
                Mix_PlayMusic(m->hoverSound, 0);
            }
        }

        return;
    }

    if (e->type == SDL_KEYDOWN && e->key.keysym.sym == SDLK_ESCAPE)
    {
        if (m->view == 0)
        {
            m->running = 0;
        }
        else
        {
            Mix_HaltMusic();
            EnigmeMenu_Init(m, m->window, m->renderer);
            m->view = 0;
        }
        return;
    }

    if (e->type != SDL_MOUSEBUTTONDOWN || e->button.button != SDL_BUTTON_LEFT)
        return;

    if (m->view == 0)
    {
        if (m->hoverQuiz)
        {
            if (m->quizClickSound)
            {
                Mix_HaltMusic();
                Mix_PlayMusic(m->quizClickSound, 0);
            }

            EnigmeMenu_Init(m, m->window, m->renderer);
            m->view = 1;
            return;
        }

        if (m->hoverPuzzle)
        {
            if (m->quizClickSound)
            {
                Mix_HaltMusic();
                Mix_PlayMusic(m->quizClickSound, 0);
            }

            printf("Puzzle mode coming soon...\n");
            return;
        }
    }
    else if (m->view == 1)
    {
        if (!m->finished)
        {
            if (m->hoverA) ans = 0;
            else if (m->hoverB) ans = 1;
            else if (m->hoverC) ans = 2;

            if (ans != -1)
            {
                if (m->quizClickSound)
                {
                    Mix_HaltMusic();
                    Mix_PlayMusic(m->quizClickSound, 0);
                }

                if (ans == m->questions[m->current].correct)
                {
                    m->correctAnswers++;
                    m->score += 10;
                    m->totalAnswered++;
                    m->roundIndex++;

                    if (m->roundIndex >= ROUND_SIZE)
                    {
                        m->finished = 1;
                        m->showHearts = 1;
                        m->endAnimStart = SDL_GetTicks();
                        m->endScale = 1.0f;
                        m->endAngle = 0.0;
                    }
                    else
                    {
                        m->current = m->roundQuestions[m->roundIndex];

                        for (int k = 0; k < 8; k++)
                        {
                            int a = rand() % 3;
                            int b = rand() % 3;

                            if (a != b)
                            {
                                char tmp[128];
                                int oldCorrect = m->questions[m->current].correct;

                                strcpy(tmp, m->questions[m->current].answers[a]);
                                strcpy(m->questions[m->current].answers[a], m->questions[m->current].answers[b]);
                                strcpy(m->questions[m->current].answers[b], tmp);

                                if (oldCorrect == a)
                                    m->questions[m->current].correct = b;
                                else if (oldCorrect == b)
                                    m->questions[m->current].correct = a;
                            }
                        }

                        m->startTime = SDL_GetTicks();
                        m->timeUp = 0;
                    }
                }
                else
                {
                    m->vies--;
                    m->wrongFlash = 1;
                    m->wrongFlashStart = SDL_GetTicks();
                    m->timeUp = 0;
                    m->totalAnswered++;
                    m->roundIndex++;

                    if (m->vies <= 0)
                    {
                        m->finished = 1;
                        m->showHearts = 0;
                        m->endAnimStart = SDL_GetTicks();
                        m->endScale = 1.0f;
                        m->endAngle = 0.0;
                    }
                    else if (m->roundIndex >= ROUND_SIZE)
                    {
                        m->finished = 1;
                        m->showHearts = 1;
                        m->endAnimStart = SDL_GetTicks();
                        m->endScale = 1.0f;
                        m->endAngle = 0.0;
                    }
                    else
                    {
                        m->current = m->roundQuestions[m->roundIndex];

                        for (int k = 0; k < 8; k++)
                        {
                            int a = rand() % 3;
                            int b = rand() % 3;

                            if (a != b)
                            {
                                char tmp[128];
                                int oldCorrect = m->questions[m->current].correct;

                                strcpy(tmp, m->questions[m->current].answers[a]);
                                strcpy(m->questions[m->current].answers[a], m->questions[m->current].answers[b]);
                                strcpy(m->questions[m->current].answers[b], tmp);

                                if (oldCorrect == a)
                                    m->questions[m->current].correct = b;
                                else if (oldCorrect == b)
                                    m->questions[m->current].correct = a;
                            }
                        }

                        m->startTime = SDL_GetTicks();
                        m->timeUp = 0;
                    }
                }
            }
        }
        else
        {
            if (m->quizClickSound)
            {
                Mix_HaltMusic();
                Mix_PlayMusic(m->quizClickSound, 0);
            }

            Mix_HaltMusic();
            EnigmeMenu_Init(m, m->window, m->renderer);
            m->view = 0;
        }
    }
}

void EnigmeMenu_Update(EnigmeMenu* m)
{
    Uint32 now = SDL_GetTicks();

    if (m->view == 1 && !m->finished)
    {
        if (now - m->startTime >= m->timeMax)
        {
            m->timeUp = 1;
            m->vies--;
            m->wrongFlash = 1;
            m->wrongFlashStart = now;
            m->totalAnswered++;
            m->roundIndex++;

            if (m->vies <= 0)
            {
                m->finished = 1;
                m->showHearts = 0;
                m->endAnimStart = now;
                m->endScale = 1.0f;
                m->endAngle = 0.0;
            }
            else if (m->roundIndex >= ROUND_SIZE)
            {
                m->finished = 1;
                m->showHearts = 1;
                m->endAnimStart = now;
                m->endScale = 1.0f;
                m->endAngle = 0.0;
            }
            else
            {
                m->current = m->roundQuestions[m->roundIndex];

                for (int k = 0; k < 8; k++)
                {
                    int a = rand() % 3;
                    int b = rand() % 3;

                    if (a != b)
                    {
                        char tmp[128];
                        int oldCorrect = m->questions[m->current].correct;

                        strcpy(tmp, m->questions[m->current].answers[a]);
                        strcpy(m->questions[m->current].answers[a], m->questions[m->current].answers[b]);
                        strcpy(m->questions[m->current].answers[b], tmp);

                        if (oldCorrect == a)
                            m->questions[m->current].correct = b;
                        else if (oldCorrect == b)
                            m->questions[m->current].correct = a;
                    }
                }

                m->startTime = SDL_GetTicks();
                m->timeUp = 0;
            }
        }
    }

    if (m->wrongFlash && now - m->wrongFlashStart > 250)
        m->wrongFlash = 0;

    if (m->view == 1 && m->finished)
    {
        float t = (now - m->endAnimStart) / 1000.0f;
        m->endScale = 1.0f + 0.35f * sinf(t * 5.0f);
        m->endAngle += 4.0;

        if (m->endAngle >= 360.0)
            m->endAngle -= 360.0;
    }
}

void EnigmeMenu_Render(EnigmeMenu* m)
{
    SDL_Rect quizRect   = { 470, 240, 340, 95 };
    SDL_Rect puzzleRect = { 470, 360, 340, 95 };
    SDL_Rect aRect      = { 390, 332, 95, 50 };
    SDL_Rect bRect      = { 390, 420, 95, 50 };
    SDL_Rect cRect      = { 390, 508, 95, 50 };
    SDL_Rect panelRect  = { 340, 290, 520, 330 };

    SDL_Color black  = { 0, 0, 0, 255 };
    SDL_Color yellow = { 255, 220, 80, 255 };
    SDL_Color red    = { 220, 60, 60, 255 };

    SDL_RenderClear(m->renderer);

    if (m->bg)
        SDL_RenderCopy(m->renderer, m->bg, NULL, NULL);
    else
    {
        SDL_SetRenderDrawColor(m->renderer, 30, 30, 40, 255);
        SDL_RenderClear(m->renderer);
    }

    #define DRAW_TEXT(FONT, TXT, X, Y, COLOR) \
    do { \
        SDL_Surface* s = TTF_RenderUTF8_Blended(FONT, TXT, COLOR); \
        if (s) { \
            SDL_Texture* t = SDL_CreateTextureFromSurface(m->renderer, s); \
            if (t) { \
                SDL_Rect rr = { X, Y, s->w, s->h }; \
                SDL_RenderCopy(m->renderer, t, NULL, &rr); \
                SDL_DestroyTexture(t); \
            } \
            SDL_FreeSurface(s); \
        } \
    } while (0)

    #define DRAW_TEXT_WRAP(FONT, TXT, X, Y, W, COLOR) \
    do { \
        SDL_Surface* s = TTF_RenderUTF8_Blended_Wrapped(FONT, TXT, COLOR, W); \
        if (s) { \
            SDL_Texture* t = SDL_CreateTextureFromSurface(m->renderer, s); \
            if (t) { \
                SDL_Rect rr = { X, Y, s->w, s->h }; \
                SDL_RenderCopy(m->renderer, t, NULL, &rr); \
                SDL_DestroyTexture(t); \
            } \
            SDL_FreeSurface(s); \
        } \
    } while (0)

    #define DRAW_TEXT_CENTER_WRAP(FONT, TXT, AREA, COLOR) \
    do { \
        SDL_Surface* s = TTF_RenderUTF8_Blended_Wrapped(FONT, TXT, COLOR, AREA.w); \
        if (s) { \
            SDL_Texture* t = SDL_CreateTextureFromSurface(m->renderer, s); \
            if (t) { \
                SDL_Rect rr; \
                rr.w = s->w; \
                rr.h = s->h; \
                rr.x = AREA.x + (AREA.w - rr.w) / 2; \
                rr.y = AREA.y + (AREA.h - rr.h) / 2; \
                SDL_RenderCopy(m->renderer, t, NULL, &rr); \
                SDL_DestroyTexture(t); \
            } \
            SDL_FreeSurface(s); \
        } \
    } while (0)

    if (m->view == 0)
    {
        DRAW_TEXT(m->titleFont, "Choose Your Mode", 420, 120, yellow);

        if (m->quizBtn)
            SDL_RenderCopy(m->renderer, (m->hoverQuiz && m->quizBtn_h) ? m->quizBtn_h : m->quizBtn, NULL, &quizRect);

        if (m->puzzleBtn)
            SDL_RenderCopy(m->renderer, (m->hoverPuzzle && m->puzzleBtn_h) ? m->puzzleBtn_h : m->puzzleBtn, NULL, &puzzleRect);
    }
    else if (m->view == 1)
    {
        if (!m->finished)
        {
            Question q = m->questions[m->current];
            float ratio = 1.0f - ((float)(SDL_GetTicks() - m->startTime) / (float)m->timeMax);
            char hud[128];
            char progress[64];
            SDL_Rect barBg;
            SDL_Rect barFill;
            SDL_Rect questionArea;

            if (ratio < 0.0f) ratio = 0.0f;
            if (ratio > 1.0f) ratio = 1.0f;

            snprintf(hud, sizeof(hud), "Score: %d", m->score);
            DRAW_TEXT(m->smallFont, hud, 390, 125, black);

            barBg.x = 385;  barBg.y = 155;  barBg.w = 220;  barBg.h = 16;
            barFill.x = 385; barFill.y = 155; barFill.w = (int)(220.0f * ratio); barFill.h = 16;

            SDL_SetRenderDrawColor(m->renderer, 60, 60, 60, 255);
            SDL_RenderFillRect(m->renderer, &barBg);

            SDL_SetRenderDrawColor(m->renderer, 20, 200, 120, 255);
            SDL_RenderFillRect(m->renderer, &barFill);

            snprintf(progress, sizeof(progress), "%d / %d", m->roundIndex + 1, ROUND_SIZE);
            DRAW_TEXT(m->smallFont, progress, 745, 148, black);

            DRAW_TEXT(m->titleFont, "QUESTION", 515, 185, yellow);

            questionArea.x = 390;
            questionArea.y = 235;
            questionArea.w = 500;
            questionArea.h = 55;

            DRAW_TEXT_CENTER_WRAP(m->font, q.question, questionArea, black);

            if (m->panel)
                SDL_RenderCopy(m->renderer, m->panel, NULL, &panelRect);

            if (m->btnA)
                SDL_RenderCopy(m->renderer, (m->hoverA && m->btnA_h) ? m->btnA_h : m->btnA, NULL, &aRect);
            if (m->btnB)
                SDL_RenderCopy(m->renderer, (m->hoverB && m->btnB_h) ? m->btnB_h : m->btnB, NULL, &bRect);
            if (m->btnC)
                SDL_RenderCopy(m->renderer, (m->hoverC && m->btnC_h) ? m->btnC_h : m->btnC, NULL, &cRect);

            DRAW_TEXT_WRAP(m->font, q.answers[0], 520, 336, 230, black);
            DRAW_TEXT_WRAP(m->font, q.answers[1], 520, 424, 230, black);
            DRAW_TEXT_WRAP(m->font, q.answers[2], 520, 512, 230, black);
        }
        else
        {
            char stats[128];

            if (m->showHearts && m->heart)
            {
                for (int i = 0; i < m->vies; i++)
                {
                    SDL_Rect dst = { 25 + i * 50, 20, 42, 42 };
                    SDL_RenderCopy(m->renderer, m->heart, NULL, &dst);
                }
            }

            if (m->vies > 0 && m->survivedTex)
            {
                int w, h;
                SDL_Rect dst;
                SDL_QueryTexture(m->survivedTex, NULL, NULL, &w, &h);
                dst.w = (int)(w * m->endScale);
                dst.h = (int)(h * m->endScale);
                dst.x = SCREEN_WIDTH / 2 - dst.w / 2;
                dst.y = SCREEN_HEIGHT / 2 - 20 - dst.h / 2;

                SDL_RenderCopyEx(m->renderer, m->survivedTex, NULL, &dst, -m->endAngle, NULL, SDL_FLIP_NONE);
            }
            else if (m->vies <= 0 && m->gameOverTex)
            {
                int w, h;
                SDL_Rect dst;
                SDL_QueryTexture(m->gameOverTex, NULL, NULL, &w, &h);
                dst.w = (int)(w * m->endScale);
                dst.h = (int)(h * m->endScale);
                dst.x = SCREEN_WIDTH / 2 - dst.w / 2;
                dst.y = SCREEN_HEIGHT / 2 - 20 - dst.h / 2;

                SDL_RenderCopyEx(m->renderer, m->gameOverTex, NULL, &dst, m->endAngle, NULL, SDL_FLIP_NONE);
            }

            snprintf(stats, sizeof(stats), "Score: %d   Correct: %d / %d", m->score, m->correctAnswers, ROUND_SIZE);
            DRAW_TEXT(m->font, stats, 430, 520, black);
            DRAW_TEXT(m->smallFont, "Click to return to menu", 500, 570, black);
        }
    }

    if (m->wrongFlash && !m->finished)
    {
        SDL_SetRenderDrawBlendMode(m->renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(m->renderer, 255, 0, 0, 85);
        SDL_RenderFillRect(m->renderer, NULL);

        if (m->timeUp)
            DRAW_TEXT(m->titleFont, "TIME UP!", 520, 320, red);
        else
            DRAW_TEXT(m->titleFont, "WRONG!", 540, 320, red);
    }

    SDL_RenderPresent(m->renderer);

    #undef DRAW_TEXT
    #undef DRAW_TEXT_WRAP
    #undef DRAW_TEXT_CENTER_WRAP
}

void EnigmeMenu_Cleanup(EnigmeMenu* m)
{
    if (m->font) TTF_CloseFont(m->font);
    if (m->titleFont) TTF_CloseFont(m->titleFont);
    if (m->smallFont) TTF_CloseFont(m->smallFont);

    if (m->bg) SDL_DestroyTexture(m->bg);
    if (m->btnA) SDL_DestroyTexture(m->btnA);
    if (m->btnA_h) SDL_DestroyTexture(m->btnA_h);
    if (m->btnB) SDL_DestroyTexture(m->btnB);
    if (m->btnB_h) SDL_DestroyTexture(m->btnB_h);
    if (m->btnC) SDL_DestroyTexture(m->btnC);
    if (m->btnC_h) SDL_DestroyTexture(m->btnC_h);
    if (m->quizBtn) SDL_DestroyTexture(m->quizBtn);
    if (m->quizBtn_h) SDL_DestroyTexture(m->quizBtn_h);
    if (m->puzzleBtn) SDL_DestroyTexture(m->puzzleBtn);
    if (m->puzzleBtn_h) SDL_DestroyTexture(m->puzzleBtn_h);
    if (m->panel) SDL_DestroyTexture(m->panel);
    if (m->heart) SDL_DestroyTexture(m->heart);
    if (m->gameOverTex) SDL_DestroyTexture(m->gameOverTex);
    if (m->survivedTex) SDL_DestroyTexture(m->survivedTex);

    if (m->quizClickSound) Mix_FreeMusic(m->quizClickSound);
    if (m->hoverSound) Mix_FreeMusic(m->hoverSound);
}
