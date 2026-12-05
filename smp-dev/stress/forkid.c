/* forkid: fork+exec while other threads take glibc's _hurd_id.lock
   (access, getuid, ...).  Reports children whose exec did not finish. */
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static volatile int stop;

static void *worker (void *arg)
{
  (void) arg;
  while (!stop)
    {
      access ("/etc/passwd", R_OK);
      (void) getuid ();
      (void) geteuid ();
    }
  return NULL;
}

int main (int argc, char **argv)
{
  int nthreads = argc > 1 ? atoi (argv[1]) : 4;
  int forks = argc > 2 ? atoi (argv[2]) : 200;
  pthread_t t[64];
  int hung = 0;
  for (int i = 0; i < nthreads; i++)
    pthread_create (&t[i], NULL, worker, NULL);
  for (int i = 0; i < forks; i++)
    {
      pid_t pid = fork ();
      if (pid == 0)
        {
          execl ("/bin/true", "true", (char *) NULL);
          _exit (127);
        }
      /* Wait up to 20 s for the child.  */
      int status, done = 0;
      for (int ms = 0; ms < 20000 && !done; ms += 10)
        {
          if (waitpid (pid, &status, WNOHANG) == pid)
            done = 1;
          else
            usleep (10000);
        }
      if (!done)
        {
          hung++;
          printf ("fork %d: child %d did not finish its exec\n", i, pid);
          fflush (stdout);
          kill (pid, SIGKILL);
          waitpid (pid, &status, 0);
        }
    }
  stop = 1;
  for (int i = 0; i < nthreads; i++)
    pthread_join (t[i], NULL);
  printf ("forks %d hung %d\n", forks, hung);
  return hung != 0;
}
