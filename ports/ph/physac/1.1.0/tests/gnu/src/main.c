// physac.h comes first, so that its definitions decide what glibc declares.
#define PHYSAC_STANDALONE
#define PHYSAC_NO_THREADS
#define PHYSAC_IMPLEMENTATION
#include <physac.h>

#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(void) {
  InitPhysics();
  PhysicsBody body = CreatePhysicsBodyCircle((Vector2){0.0f, 0.0f}, 2.0f, 1.0f);
  // The mass is the area times the density.
  if (fabs(body->mass - M_PI * 4.0) > 1e-4) {
    fprintf(stderr, "mass %f\n", body->mass);
    return 1;
  }
  char *name = strdup("physac");
  usleep(10000);  // several time steps
  RunPhysicsStep();
  if (body->position.y <= 0.0f) {
    fputs("the body did not fall\n", stderr);
    return 1;
  }
  DestroyPhysicsBody(body);
  ClosePhysics();
  printf("%s ok\n", name);
  free(name);
  return 0;
}
