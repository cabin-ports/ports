#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <cstdio>

// A program without its own main: SDL calls these functions.
struct State {
  Uint32 type;
  int sum;
};

SDL_AppResult SDL_AppInit(void **appstate, int, char **) {
  if (!SDL_Init(SDL_INIT_EVENTS))
    return SDL_APP_FAILURE;
  State *state = new State();
  *appstate = state;
  state->type = SDL_RegisterEvents(1);
  for (int i = 1; i <= 4; i++) {
    SDL_Event event;
    SDL_zero(event);
    event.type = state->type;
    event.user.code = i;
    if (!SDL_PushEvent(&event))
      return SDL_APP_FAILURE;
  }
  return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event) {
  State *state = static_cast<State *>(appstate);
  if (event->type == state->type)
    state->sum += event->user.code;
  return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void *appstate) {
  if (static_cast<State *>(appstate)->sum == 1 + 2 + 3 + 4)
    return SDL_APP_SUCCESS;
  std::fprintf(stderr, "SDL_AppEvent did not get the events\n");
  return SDL_APP_FAILURE;
}

void SDL_AppQuit(void *appstate, SDL_AppResult) {
  delete static_cast<State *>(appstate);
}
