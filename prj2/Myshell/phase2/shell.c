/* $begin shellmain */
#include "csapp.h"
#include "shell.h"
#define MAXARGS 128

/* reaps child processes until every child processes are terminated */
void SigchldHandler(int sig) {
  int olderrno = errno;
  int status;
  pid_t pid;
  
  /* if process was reaped, sets terminated status 
     (will be deleted at next shell loop) */
  while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
    if (WIFEXITED(status) || WIFSIGNALED(status)) {
      TerminateJob(pid);
    }
  }
  errno = olderrno;
}

/* SIGINT가 전송될 경우 포그라운드 프로세스를 kill하고 셸로 돌아온다. */
void SigintHandler(int sig) {
  int olderrno = errno;
  if (foreground_pid != 0) { /* if foreground_pid is not 0, */
    kill(-foreground_pid, SIGINT); /* then sends SIGINT to process group */
    /* DeleteJob() is not async-signal-safe, so just changes the state*/
    TerminateJob(foreground_pid);
  } else {

  }
  errno = olderrno;
}

/* SIGTSTP이 전송될 경우 포그라운드 프로세스를 정지시키고 셸로 돌아온다. */
void SigtstpHandler(int sig) {
  int olderrno = errno;
  if (foreground_pid != 0) { /* if foreground_pid is not 0, */
    kill(-foreground_pid, SIGSTOP); /* then sends SIGSTOP to process group */
    StopJob(foreground_pid);
    foreground_pid = 0;
  }
  errno = olderrno;
}

int main() {
  InitJoblist();
  
  char cmdline[MAXLINE]; /* Command line */
  
  /* set masks ready to block SIGINT, SIGCHLD, SIGTSTP
    (uses when forks child process()) */
  Sigemptyset(&prev);
  Sigemptyset(&mask);
  Sigaddset(&mask, SIGCHLD);

  /* installs signal handler */
  Signal(SIGCHLD, SigchldHandler);
  Signal(SIGINT, SigintHandler);
  Signal(SIGTSTP, SigtstpHandler);

  while (1) {
    foreground_pid = 0; /* resets foreground_pid */
    CleanupJoblist();   /* deletes all terminated jobs */
    
    /* Read */
    printf("CSE4100-SP-P2> ");
    fgets(cmdline, MAXLINE, stdin);
    if (feof(stdin))
      exit(0);

    /* Evaluate */
    eval(cmdline);
  }
}
/* $end shellmain */

/* wrapper function for chdir() */
void Chdir(char* dir) {
  if (chdir(dir) < 0)
    fprintf(stderr, "cd: %s: No such file or directory\n", dir);
}

/* $begin eval */
/* eval - Evaluate a command line */
void eval(char *cmdline) {
  char buf[MAXLINE];
  char *commands[MAXARGS]; /* Holds each pipeline command line */
  int cmd_cnt;                      /* number of commands */
  int bg;                           /* 1: background 0: foreground */
  pid_t pgid;
  
  strcpy(buf, cmdline);

  cmd_cnt = parseline_by_pipe(commands, buf);
  
  /* checks given command is background */
  int idx = strlen(cmdline) - 1;
  while (cmdline[idx] == '\n' || cmdline[idx] == ' ')
    idx--;
  bg = (cmdline[idx] == '&');

  if (cmdline[0] == '&') return;

  /* stores file descriptors */
  int old_stdin = dup(STDIN_FILENO);
  int old_stdout = dup(STDOUT_FILENO);

  /* block SIGCHLD */
  Sigprocmask(SIG_BLOCK, &mask, &prev);

  /* evaluate first command and execute next commands... recursively */
  pgid = recursive_eval(cmdline, commands, 0, 0, cmd_cnt, bg);    

  /* restores file descriptor */
  Dup2(old_stdin, STDIN_FILENO);
  Dup2(old_stdout, STDOUT_FILENO);

  sleep(0);
  /* Parent waits for foreground job to terminate */
  if (pgid != -1 && !isBackground(pgid)) {
    int status;
    /* waits until every childs are exitted or one child stopped */
    while (waitpid(-pgid, &status, WUNTRACED) > 0) {
      /* if there exists stopped child, returns */
      if (WIFSTOPPED(status)) {
        foreground_pid = 0;
        bg = 1;
        StopJob(pgid);
        break;
      }
    }
    if (FindJob(pgid)->state != STOPPED && errno == ECHILD)
      TerminateJob(pgid);
  }
  // fprintf(stdout, "[%d] %d\n", pgid, exitted_jobs);

  /* unblocks signal after inserting job, for parents */
  Sigprocmask(SIG_SETMASK, &prev, NULL);  
}

int isBackground(pid_t pgid) {
  job* found_job;
  if ((found_job = FindJob(pgid)) == NULL)
    return 1; /* job이 존재하지 않는다면 이미 종료된 명령어로 간주 */
  return found_job->bg;
}

/* the pipeline version of exec() */
int recursive_eval(char* cmdline, char **commands, pid_t pgid, int index, int cmd_cnt, int bg) { 
  char *argv[MAXARGS]; /* Argument list execve() */
  int fd[2];           /* file_descriptor, 0: read, 1: write */
  pid_t pid;           /* Process id */

  parseline(commands[index], argv);

  /* ignore empty lines */ 
  if (argv[0] == NULL)   
    return -1;
  if (!strcmp(argv[0], "&")) 
    return -1;
  
  /* if not last command, connects pipe */
  if (index != cmd_cnt - 1) {
    if (pipe(fd) < 0) {
      fprintf(stderr, "pipe error\n");
      return -1;
    };
  }

  int is_builtin;    
  if (!(is_builtin = builtin_command(argv, bg))) {
    /* child runs user job */        
    if ((pid = Fork()) == 0) {       
      /* sets signal handler to default */    
      Signal(SIGCHLD, SIG_DFL);
      Signal(SIGINT, SIG_DFL);
      Signal(SIGTSTP, SIG_DFL);
      
      /* set pid as process group */
      if (index == 0) setpgid(0, getpid());
      else setpgid(0, pgid);

      if (index < cmd_cnt - 1) {  
        close(fd[0]);
        Dup2(fd[1], STDOUT_FILENO);
        close(fd[1]); 
      }

      /* unblock signals for child */
      Sigprocmask(SIG_SETMASK, &prev, NULL);

      /* if child fails to execute execvp(), then terminates it */
      if (execvp(argv[0], argv) < 0) {
        printf("%s: Command not found.\n", argv[0]);
        exit(0);
      }
    }
    /* child dies at this point*/
    else {
      if (index == 0) setpgid(pid, pid);
      else setpgid(pid, pgid);
    }
  }

  /* if first process, stores pid as foreground process group id */
  if (pgid == 0) {
    pgid = pid; /* sets pgid to child id */
    foreground_pid = pid;
    /* builtin 명령이고 백그라운드 프로세스가 아니면 즉시 종료 */
    if (!is_builtin || cmd_cnt != 1)
      InsertJob(pid, cmdline, bg); /* add job for parent child */
  }

  if (index != cmd_cnt - 1) {    
    close(fd[1]);
    Dup2(fd[0], STDIN_FILENO);
    close(fd[0]);
  }

  bg = isBackground(pgid);
  if (index != cmd_cnt - 1) /* if last commands, doesn't call recursive_eval */
    recursive_eval(cmdline, commands, pgid, index + 1, cmd_cnt, bg);

  return pgid;
} 

/* If first arg is a builtin command, run it and return true */
int builtin_command(char **argv, int bg) {
  if (!strcmp(argv[0], "exit")) /* quit command */
    exit(0);

  if (!strcmp(argv[0], "cd"))   /* change directory */
    return builtin_cd(argv);

  if (!strcmp(argv[0], "jobs")) /* print joblist */
    return builtin_jobs(argv, bg);

  if (!strcmp(argv[0], "kill")) /* kill specific job */
    return builtin_kill(argv);

  if (!strcmp(argv[0], "fg"))   /* brings process to foreground */
    return builtin_fg(argv);

  if (!strcmp(argv[0], "bg"))   /* executes process in background */
    return builtin_bg(argv);
  
  return 0; /* Not a builtin command */
}
/* $end eval */

int builtin_kill(char** argv) {
  job* found_job;
  if (argv[1] == NULL) {
    fprintf(stdout, "usage: kill %%[job_id]\n");
    return 1;
  }

  int job_id;
  if (argv[1][0] == '%') {
    int len = strlen(argv[1]);
    for (int i = 0; i < len; i++) 
      argv[1][i] = argv[1][i+1];
  }
  job_id = atoi(argv[1]);

  if ((found_job = FindJobByJobid(job_id)) == NULL) {
    fprintf(stderr, "kill: cannot find job [%d]\n", job_id);
    return 1;
  }

  /* kills every process in pgid */
  pid_t pgid = found_job->pid;
  // foreground_pid = 0;
  if (found_job->state == STOPPED)
    kill(-pgid, SIGCONT);
  kill(-pgid, SIGINT);
  TerminateJob(pgid);

  /* reaps every process in pgid */  
  sleep(0);
  int status;
  while (waitpid(-pgid, &status, 0) > 0) 
    ;
  fprintf(stdout, "[%d] %-20s %s", found_job->job_id, "Terminated", found_job->cmdline);
}

int builtin_bg(char** argv) {
  job* found_job;
  if (argv[1] == NULL) {
    fprintf(stdout, "usage: bg %%[job_id]");
    return 1;
  }

  int job_id;
  if (argv[1][0] == '%') {
    int len = strlen(argv[1]);
    for (int i = 0; i < len; i++) 
      argv[1][i] = argv[1][i+1];
  }
  job_id = atoi(argv[1]);

  if ((found_job = FindJobByJobid(job_id)) == NULL) {
    fprintf(stderr, "bg: No such job [%d]\n", job_id);
    return 1;
  }

  /* executes job by SIGCONT */
  pid_t pgid = found_job->pid;
  found_job->state = RUNNING;
  found_job->bg = 1;
  int status;
  kill(-pgid, SIGCONT);

  return 1;
}

int builtin_fg(char** argv) {
  job* found_job;
  if (argv[1] == NULL) {
    fprintf(stdout, "usage: fg %%[job_id]");
    return 1;
  }

  int job_id;
  if (argv[1][0] == '%') {
    int len = strlen(argv[1]);
    for (int i = 0; i < len; i++) 
      argv[1][i] = argv[1][i+1];
  }
  job_id = atoi(argv[1]);
  
  if (job_id < 1 || job_id > jobs->job_cnt) {
    fprintf(stdout, "fg: invalid job id");
    return 1;
  }

  if ((found_job = FindJobByJobid(job_id)) == NULL) {
    fprintf(stderr, "fg: cannot find job [%d]", job_id);
    return 1;
  }

  /* bring jobs to foreground by SIGCONT */
  pid_t pgid = found_job->pid;
  foreground_pid = pgid;
  kill(-pgid, SIGCONT);
  found_job->state = RUNNING;

  sleep(0);
  int status;
  while (waitpid(-pgid, &status, WUNTRACED) > 0) {
    /* if there exists stopped child, returns */
    if (WIFSTOPPED(status)) {
      foreground_pid = 0;
      found_job->bg = 1;
      StopJob(pgid);
      break;
    }
  }
  if (found_job->state != STOPPED && errno == ECHILD)
    TerminateJob(pgid);

  return 1;
}

int builtin_jobs(char **argv, int bg) {
  if (argv[1] != NULL || bg) {
    fprintf(stdout, "jobs: cannot apply options to jobs command\n");
    return 1;
  }

  job* current_job = jobs->head->next;
  while (current_job != jobs->tail) {
    int job_id = current_job->job_id;
    char current_state[128];
    switch (current_job->state) {
      case RUNNING:
        strcpy(current_state, "RUNNING");
        break;
      case TERMINATED:
        strcpy(current_state, "TERMINATED");
        break;
      case STOPPED:
        strcpy(current_state, "STOPPED");
        break;
    }
    fprintf(stdout, "[%d] %-20s %s", job_id, current_state, current_job->cmdline);

    current_job = current_job->next;
  }
  return 1;
}

/* change directory command */    
int builtin_cd(char **argv) {
  char cur_directory[PATH_LENGTH];

  if (getcwd(cur_directory, sizeof(cur_directory)) == NULL)
    fprintf(stderr, "cannot get current directory path\n");

  if (argv[1] == NULL || !strcmp(argv[1], "~"))
    Chdir(getenv("HOME"));

  else if (!strcmp(argv[1], "-")) { /* if second arg is -, go to previous directory */
    if (prev_directory == NULL) strcpy(prev_directory, cur_directory); 
    Chdir(prev_directory);
  }

  else if (chdir(argv[1]) < 0) 
    fprintf(stderr, "cd: %s: No such file or directory\n", argv[1]);
  
  strcpy(prev_directory, cur_directory);
  return 1;  
}

/* $begin parseline */
/* parseline - Parse the command line and build the argv array */
int parseline(char *buf, char **argv) {
  char *delim; /* Points to first space delimiter */
  int argc;    /* Number of args */
  int bg;      /* Background job? */
  int grep;
  
  buf[strlen(buf) - 1] = ' ';   /* Replace trailing '\n' with space */
  while (*buf && (*buf == ' ')) /* Ignore leading spaces */
    buf++;

  /* Build the argv list */
  argc = 0;
  while (*buf != '\0') {
    if (*buf == '\"' || *buf == '\'') {
      char quote = *buf; /* stores current quotation */
      buf++;
      argv[argc++] = buf;
      
      /* find closing quotation */
      delim = strchr(buf, quote);
      /* closing quotation이 없으면 남은 문자열 하나로 처리 */
      if (delim == NULL) break;
      *delim = '\0';
      buf = delim + 1;

      while (*buf && (*buf == ' '))
        buf++;
    } else {
      argv[argc++] = buf;
      delim = strchr(buf, ' ');
      if (delim) {
        *delim = '\0';
        buf = delim + 1;
        while (*buf && (*buf == ' '))
          buf++;
      } else {
        /* 더 이상 공백이 없으면 남은 문자열을 하나로 처리 */
        break;
      }
    }
  }

  argv[argc] = NULL;

  if (argc == 0) /* Ignore blank line */
    return 1;
  
  /* Should the job run in the background? */
  if ((bg = (*argv[argc - 1] == '&')) != 0)
    argv[--argc] = NULL;

  int idx = strlen(argv[argc - 1]) - 1;
  if (idx > 1 && argv[argc - 1][idx] == '&') {
    bg = 1;
    argv[argc - 1][idx] = '\0';
  }

  /* 공백 문자만 있을 경우 종료*/
  while (argc > 0) {
    char *s = argv[argc - 1];
    char *p = s;
    while (*p && isspace((unsigned char)*p))
      p++;
    if (*p == '\0')
      argv[--argc] = NULL;
    else
      break;
  }
  
  return bg;
}
/* $end parseline */

int parseline_by_pipe(char** commands, char* buf) {
  int cmd_cnt = 0;  
  commands[cmd_cnt] = strtok(buf, "|");
  while (commands[cmd_cnt] != NULL) {
    cmd_cnt++;
    commands[cmd_cnt] = strtok(NULL, "|");
  }
  return cmd_cnt;
}