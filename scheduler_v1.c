/* Georgatou Foteini, 1108358/
/Katsanta Paraskeuh, 1112134/
/Kyriazopoulou Eleftheria , 1112109 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>

#define FCFS_PRIO 0
#define FCFS_PNP 1
#define PROC_NEW 0
#define PROC_STOPPED 1
#define PROC_RUNNING 2
#define PROC_EXITED 3

//Κάθε εφαρμογή που πρόκειται να εκτελεστεί από τον δρομολογητή περιγράφεται με μία κατάλληλη δομή δεδομένων
typedef struct proc_desc {
    struct proc_desc *next;
    char name[80];
    int prio; // prosthetv thn protetraiothta
    int pid;
    int status;
    double t_submission, t_start, t_end;
} proc_t;

void sigchld_handler(int signo, siginfo_t *info, void *context);
void fcfs_prio();
void fcfs_pnp();
//void check_running_process();
void  preempt_running();
void next_process();
void scheduler_sleep(int seconds);

int policy = FCFS_PRIO;
proc_t *running_proc; //global metablhth
double global_t;

double proc_gettime() //returns current time
{
    struct timeval tv;
    gettimeofday(&tv, 0);
    return (double) (tv.tv_sec+tv.tv_usec/1000000.0);
}

//ουρά προτεραιότητας
struct single_queue {
    proc_t	*first;
    proc_t	*last;
    long members;
};

struct single_queue global_q; //A global process queue
#define proc_queue_empty(q) ((q)->first==NULL) //elegxei an h oura einai adeia
void proc_queue_init (register struct single_queue * q) //arxikopoihsh ths ouras
{
    q->first = q->last = NULL;
    q->members = 0;
}

proc_t *proc_rq_dequeue () //apo edv pairnv thn prvth diergasia ap thn oura pou tha ektelestei
{
    register proc_t *proc;

    proc = global_q.first;
    if (proc==NULL) return NULL;

    proc = global_q.first;
    if (proc!=NULL) {
        global_q.first = proc->next;
        proc->next = NULL;
    }

    return proc;
}

void proc_to_rq_end (register proc_t *proc)
{
    if (proc_queue_empty (&global_q))
        global_q.first = global_q.last = proc;
    else {

        global_q.last->next = proc;
        global_q.last = proc;
        proc->next = NULL;

    }
}

void proc_to_rq_with_priority (register proc_t *proc)
{
    if (proc_queue_empty (&global_q)){
        global_q.first = global_q.last = proc;
        proc->next = NULL;
        return;
    }
    if (proc->prio > global_q.first->prio) {
        proc->next = global_q.first;
        global_q.first = proc;
        return;
    }

    proc_t *cur = global_q.first;
    while (cur->next != NULL && cur->next->prio >= proc->prio) {
        cur = cur->next;
    }
    proc->next = cur->next;
    cur->next = proc;
    if (proc->next == NULL)
        proc_to_rq_end(proc);
}

void err_exit(char *msg)
{
    printf("Error: %s\n", msg);
    exit(1);
}
/*
void print_queue()
{
    proc_t *proc;

    proc = global_q.first;
    while (proc != NULL) {
        printf("running_proc: [name:%s pid:%d]\n",
               proc->name, proc->pid);
        proc = proc->next;
    }
}
*/
int main(int argc,char **argv) {
    FILE *input;
    char exec[80];
    proc_t *proc;
    int prio;
    int c;

    struct sigaction sig_act;
    sigemptyset(&sig_act.sa_mask);
    sig_act.sa_handler = 0;
    sig_act.sa_flags = SA_SIGINFO | SA_NOCLDSTOP;
    sig_act.sa_sigaction = sigchld_handler;
    sigaction (SIGCHLD,&sig_act,NULL);

    if (argc == 1) {
        err_exit("invalid usage");
    } else if (argc == 2) {
        input = fopen(argv[1],"r");
        if (input == NULL) err_exit("invalid input file name");
    } else if (argc > 2) {
        if (!strcmp(argv[1],"FCFS_PRIO")) {
            policy = FCFS_PRIO;
            input = fopen(argv[2],"r");
            if (input == NULL) err_exit("invalid input file name");
        } else if (!strcmp(argv[1],"FCFS_PNP")) {
            policy = FCFS_PNP;
            input = fopen(argv[2],"r");
        } else {
            err_exit("invalid usage");
        }
    }

    while ((c=fscanf(input, "%s", exec))!=EOF) {
        if(!strcmp(exec, "sleep")){
            int x;
            if(fscanf(input, "%d", &x)==1 && x>0){
                printf("sleep %d\n",x);
                scheduler_sleep(x);
            }
            continue;
        }
        if(fscanf(input, "%d", &prio)!=1){
            err_exit("missing priority");
        }
        proc =malloc(sizeof(proc_t));
        if(!proc) err_exit("malloc failed");

        proc->next=NULL;
        strcpy(proc->name, exec);
        proc->prio= prio;
        proc->pid = -1;
        proc->status = PROC_NEW;
        proc->t_submission = proc_gettime();
        proc_to_rq_with_priority(proc);
    }

    global_t = proc_gettime();
    switch (policy) {
        case FCFS_PNP:
            fcfs_pnp();
            break;

        case FCFS_PRIO:
            fcfs_prio();
            break;

        default:
            err_exit("Unimplemented policy");
            break;
    }

    printf("WORKLOAD TIME: %.2lf secs\n", proc_gettime()-global_t);
    printf("scheduler exits\n");
    return 0;
}

void scheduler_sleep(int seconds){
    // xrhsimopoiv loop gia na elegxv se ti fash briskontai oi diergasies
    struct timespec ts;
    ts.tv_sec  = seconds;
    ts.tv_nsec = 100000000;
    nanosleep(&ts, NULL);
    // preemptive logic oso o scheduler koimatai oi diergasies trexoun
    //check_running_process();
    if(running_proc==NULL){
        next_process();
    }
    if(policy==0){ //FCFS_PRIO
        preempt_running();
    }
}


void sigchld_handler(int signo, siginfo_t *info, void *context)
{
    int status;
    pid_t pid;

    while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
        printf("child %d exited\n", info->si_pid);
        if (running_proc == NULL) {
            printf("warning: running_proc==NULL\n");
        } else if (running_proc->pid == info->si_pid) {
            running_proc->status = PROC_EXITED;
            proc_t *proc = running_proc;
            proc->t_end = proc_gettime();
            printf("PID %d - CMD: %s\n", proc->pid, proc->name);
            printf("\tElapsed time(turnaround) = %.2lf secs\n", proc->t_end - proc->t_submission);
            printf("\tExecution time = %.2lf secs\n", proc->t_end - proc->t_start);
            printf("\tWorkload time = %.2lf secs\n", proc->t_end - global_t);
            running_proc=NULL;

        } else {
            printf("warning: running %d exited %d\n", running_proc->pid, info->si_pid);
        }

    }
}

void next_process(){ // etoimazei thn epomenh diergasia h tha exei stamathsei h tha einai kainourgia
    int pid;
    if (running_proc) return;
    if (proc_queue_empty(&global_q)) return;

    proc_t *proc = proc_rq_dequeue();
    //running_proc=proc;
    if (proc->status == PROC_NEW) {
        proc->t_start = proc_gettime();
        pid = fork();
        if (pid < 0) err_exit("fork failed");
        if (pid == -1) {
            err_exit("fork failed!");
        }
        if (pid == 0) {
            printf("executing %s\n", proc->name);
            execl(proc->name, proc->name, NULL);
        }
        else {
            proc->pid = pid;
            running_proc = proc;
            proc->status = PROC_RUNNING;
            printf("Executing process with name %s and pid %d\n", proc->name, proc->pid);

            if (proc->status == PROC_EXITED) {
            }
        }
    }
    if (proc->status == PROC_STOPPED) {
        proc->status = PROC_RUNNING;
        running_proc = proc;
        kill(proc->pid, SIGCONT);

        if (proc->status == PROC_EXITED) {
        }
    }
    else if (proc->status == PROC_EXITED) {
        printf("process has exited\n");
    }
    else if (proc->status == PROC_RUNNING) {
        printf("WARNING: Already running process\n");
    }
    else {
        err_exit("Unknown process status");
    }
}

void preempt_running(){ // kanei preempting sth diarkeia leitourgias tou scheduler
    if (running_proc) return;
    if (proc_queue_empty(&global_q)) return;
    proc_t *proc=running_proc;
    proc_t *first = global_q.first;
    if (first->prio > proc->prio) {
        kill(proc->pid, SIGSTOP);
        proc->status = PROC_STOPPED;
        proc_to_rq_with_priority(proc);
        proc = NULL;
    }
}

void fcfs_prio() {

    struct timespec ts = {0, 100000000}; // 100 ms o scheduler elegxei an exei erthei allh diergasia
    proc_t *proc;
    while ((proc_rq_dequeue())!=NULL||running_proc) {
        //check_running_process();
        preempt_running();
        if (proc)
            printf("Running process: %s\n", running_proc->name);
        else {
            next_process();
        }
        nanosleep(&ts, NULL);
    }
}

void fcfs_pnp()
{
    proc_t *proc;
    int pid;
    int status;

    while ((proc=proc_rq_dequeue()) != NULL||proc) {
        // printf("Dequeued process with name %s\n", proc->name);
        if (proc->status == PROC_NEW) {
            proc->t_start = proc_gettime();
            pid = fork();
            if (pid == -1) {
                err_exit("fork failed!");
            }
            if (pid == 0) {
                printf("executing %s\n", proc->name);
                fflush(stdout);
                execl(proc->name, proc->name, NULL);
                perror("execl");
                exit(1);
            } else {
                proc->pid = pid;
                proc->status = PROC_RUNNING;
                pid = waitpid(proc->pid, &status, 0);
                proc->status = PROC_EXITED;
                if (pid < 0) err_exit("waitpid failed");
                proc->t_end = proc_gettime();
                printf("PID %d - CMD: %s\n", pid, proc->name);
                printf("\tElapsed time = %.2lf secs\n", proc->t_end-proc->t_submission);
                printf("\tExecution time = %.2lf secs\n", proc->t_end-proc->t_start);
                printf("\tWorkload time = %.2lf secs\n", proc->t_end-global_t);
            }
        }
    }
}