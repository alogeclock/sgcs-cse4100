
#include <errno.h>
#define PATH_LENGTH 1024
#define MAX_CMDLINE

volatile sig_atomic_t foreground_pid;

typedef enum job_state {
  RUNNING, STOPPED, TERMINATED
} job_state;

typedef struct job {
  pid_t pid;
  int job_id;
  int bg;                   /* 1: background, 0: foreground */
  job_state state;
  char cmdline[MAXLINE];
  struct job *next, *prev;
} job;

typedef struct joblist {
  int job_cnt;
  struct job *head;
  struct job *tail;
} joblist;

char prev_directory[PATH_LENGTH];
sigset_t mask;
sigset_t prev;
struct joblist *jobs;

void InitJoblist() {
  jobs = (joblist*)malloc(sizeof(joblist));
  jobs->head = (job*)malloc(sizeof(job));
  jobs->tail = (job*)malloc(sizeof(job));

  jobs->job_cnt = 0;
  
  jobs->head->job_id = 0;
  jobs->head->prev = NULL;
  jobs->head->next = jobs->tail;

  jobs->tail->job_id = 0;
  jobs->tail->prev = jobs->head;
  jobs->tail->next = NULL;
}

void InsertJob(pid_t pid, char* cmdline, int bg) {
  jobs->job_cnt++;

  /* insert job contents */
  job *current_job = (job*)malloc(sizeof(job));
  current_job->bg = bg;
  current_job->pid = pid;
  current_job->state = RUNNING;
  strcpy(current_job->cmdline, cmdline);

  /* insert job to the tail of jobs */
  current_job->next = jobs->tail;
  current_job->prev = jobs->tail->prev;
  jobs->tail->prev->next = current_job;
  jobs->tail->prev = current_job;
  current_job->job_id = current_job->prev->job_id + 1;
}

/* finding jobs by pid from joblist
   return NULL if job does not exist, pointer of job otherwise */
job* FindJob(pid_t pid) {
  job* current_job = jobs->head;
  while (current_job != jobs->tail) {
    if (pid == current_job->pid) return current_job;
    current_job = current_job->next;
  }
  return NULL;
}

job* FindJobByJobid(int searching_id) {
  job *current_job = jobs->head;
  while (current_job != jobs->tail) {
    if (current_job->job_id == searching_id) 
      return current_job;
    current_job = current_job->next;
  }
  return NULL;
}

void TerminateJob(pid_t pid) {
  job* terminated_job;
  if ((terminated_job = FindJob(pid)) == NULL) /* not job */
    return;
  terminated_job->state = TERMINATED;
}

void DeleteJob(job *deleted_job) {
  if (deleted_job == NULL) {
    fprintf(stderr, "DeleteJob: cannot find process [%d]\n", deleted_job->pid);
    return;
  }
  jobs->job_cnt--;
  deleted_job->prev->next = deleted_job->next;
  deleted_job->next->prev = deleted_job->prev;
  free(deleted_job);
}

void CleanupJoblist() {
  job *current_job = jobs->head->next;
  job *next_job;

  while (current_job != jobs->tail) {
    next_job = current_job->next;
    if (current_job->state == TERMINATED)
      DeleteJob(current_job);
    current_job = next_job;
  }
}

void StopJob(pid_t pid) {
  job* stopped_job;
  if ((stopped_job = FindJob(pid)) == NULL) {
    fprintf(stderr, "StopJob: cannot find job %d\n", pid);
    return;
  }
  stopped_job->bg = 1;
  stopped_job->state = STOPPED;
}

/* wrapper function for chdir() */
void Chdir(char* dir);

void SigchldHandler(int sig);
void SigintHandler(int sig);
void SigtstpHandler(int sig);

/* Function prototypes */
void eval(char *cmdline);
int recursive_eval(char* cmdline, char **commands, int pgid, int index, int cmd_cnt, int bg);
void exec(char *cmdline, pid_t pgid);
void pipe_exec(char *cmdline, pid_t pgid);
int isBackground(pid_t pgid);
int parseline(char *buf, char **argv);
int builtin_command(char **argv, int bg);

int builtin_cd(char **argv);
int builtin_fg(char** argv);
int builtin_bg(char** argv);
int builtin_jobs(char **argv, int bg);
int builtin_kill(char **argv);

int parseline_by_pipe(char** commands, char* buf);
int parseline(char *buf, char **argv);