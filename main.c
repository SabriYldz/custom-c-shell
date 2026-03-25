#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <signal.h>
#include <fcntl.h>   /* I/O redirection için: open(), O_CREAT, O_TRUNC, O_APPEND */

#define MAX_LINE 80 /* 80 chars per line, per command, should be enough. */
#define MAX_BACKGROUND_PROCESS 5

pid_t backgroundProccesses[MAX_BACKGROUND_PROCESS] = {0};
pid_t foreground_pid = -1;

struct aliasStruct{
    char token[512];
    char abbreviation[128];
    struct aliasStruct* next;
};

typedef struct aliasStruct aliasNode;
typedef aliasNode* aliasPointer;

void addAlias(aliasPointer *head, char* token, char* abbreviation){
    aliasPointer alias = malloc(sizeof(aliasNode));
    strcpy(alias->token,token);
    strcpy(alias->abbreviation,abbreviation);
    alias->next = NULL;
    if(*head == NULL){
        *head = alias;
    }
    else{
        aliasPointer tempPointer = *head;
        while(tempPointer->next != NULL){
            tempPointer = tempPointer->next;
        }
        tempPointer->next = alias;
    }
}

char* searchAlias(aliasPointer *head, char* abbreviation){
    if(*head == NULL) return "";
    aliasPointer tempPointer = *head;
    do{
        if(strcmp(tempPointer->abbreviation, abbreviation) == 0){
            return tempPointer->token;
        }
        tempPointer = tempPointer->next;
    }
    while(tempPointer != NULL);
    return "";
}

int deleteAlias(aliasPointer *head, char* abbreviation){
    if(*head == NULL) return -1;
    aliasPointer tempPointer = *head;
    if(strcmp(tempPointer->abbreviation,abbreviation) == 0){
        *head = tempPointer->next;
        free(tempPointer);
        return 0;
    }
    else{
        aliasPointer topPointer = tempPointer;
        while(tempPointer->next != NULL){
            tempPointer = tempPointer->next;
            if(strcmp(tempPointer->abbreviation,abbreviation) == 0){
                topPointer->next = tempPointer->next;
                free(tempPointer);
                return 0;
            }
            topPointer = tempPointer;
        }
    }
    return -1;
}

void setup(char inputBuffer[], char *args[],int *background, int isAlias, char* aliasString)
{
    int length, /* # of characters in the command line */
        i,      /* loop index for accessing inputBuffer array */
        start,  /* index where beginning of next command parameter is */
        ct;     /* index of where to place the next parameter into args[] */
    
    ct = 0;
        
    /* read what the user enters on the command line */
    if(!isAlias)
        length = read(STDIN_FILENO,inputBuffer,MAX_LINE);
    
    if(isAlias){
        length = strlen(aliasString);
        strcpy(inputBuffer,aliasString);
    }

    start = -1;
    if (length == 0)
        exit(0);            /* ^d was entered, end of user command stream */

    if ( (length < 0) && (errno != EINTR) ) {
        perror("error reading the command");
        exit(-1);
    }

    /* Debug istersen aç:
    printf(">>%s<<",inputBuffer);
    */

    for (i=0;i<length;i++){ /* examine every character in the inputBuffer */

        switch (inputBuffer[i]){
            case ' ':
            case '\t' :               /* argument separators */
                if(start != -1){
                    args[ct] = &inputBuffer[start];    /* set up pointer */
                    ct++;
                }
                inputBuffer[i] = '\0'; /* add a null char; make a C string */
                start = -1;
                break;

            case '\n':                 /* should be the final char examined */
                if (start != -1){
                    args[ct] = &inputBuffer[start];     
                    ct++;
                }
                inputBuffer[i] = '\0';
                args[ct] = NULL; /* no more arguments to this command */
                break;

            default :             /* some other character */
                if (start == -1)
                    start = i;
                if (inputBuffer[i] == '&'){
                    *background  = 1;
                    inputBuffer[i-1] = '\0';
                }
        } /* end of switch */
    }    /* end of for */
    args[ct] = NULL; /* just in case the input line was > 80 */

    /* Debug istersen aç:
    for (i = 0; i <= ct; i++)
        printf("args %d = %s\n",i,args[i]);
    */
} /* end of setup routine */
 
void handle_sigtstp(int sig) {
    if (foreground_pid > 0) {
        kill(-foreground_pid, SIGKILL); 
        printf("\nForeground processes has been terminated\n");
        foreground_pid = -1;
    } else {
        printf("\nThere is no foreground process\n");
    }
}
 
 
int main(void)
{
    char inputBuffer[MAX_LINE]; /*buffer to hold command entered */
    int background; /* equals 1 if a command is followed by '&' */
    char *args[MAX_LINE/2 + 1]; /*command line arguments */
    
    aliasPointer head = NULL;
    
    signal(SIGTSTP,handle_sigtstp);
    
    while (1){
        pid_t zombiID;
        while ((zombiID = waitpid(-1, NULL, WNOHANG)) > 0) {
            printf("[PID %d] Background process was terminated\n", zombiID);
            int i;
            for (i = 0; i < MAX_BACKGROUND_PROCESS; i++) {
                if (backgroundProccesses[i] == zombiID) {
                    backgroundProccesses[i] = 0;
                    break;
                }
            }
        }

        foreground_pid = -1;
        background = 0;

        printf("myshell: ");
        fflush(stdout);

        /*setup() calls exit() when Control-D is entered */
        setup(inputBuffer, args, &background,0,"");

        char* paths = getenv("PATH");
        char cpyPath[2048];
        strcpy(cpyPath,paths);
        
        /* Search for aliases */
        char aliasString[128]; 
        strcpy(aliasString,searchAlias(&head,args[0]));
        if(strcmp(aliasString,"") != 0){
            setup(inputBuffer, args, &background,1,aliasString);
        }

        /* Built-in commands */

        /* alias */
        if(args[0] != NULL && strcmp(args[0],"alias") == 0){
            if(args[1] != NULL && strcmp(args[1],"-l") == 0 && args[2] == NULL){
                aliasPointer currAlias = head;
                while(currAlias != NULL){
                    char tempToken[512];
                    strcpy(tempToken,currAlias->token);
                    tempToken[strlen(tempToken)-1] = '\0';
                    printf("%s \"%s\"\n",currAlias->abbreviation,tempToken);
                    currAlias = currAlias->next;
                }
                    
                continue;
            }
            
            int argsCount = 0;
            while(args[argsCount] != NULL) argsCount++;
            if(argsCount < 3){
                perror("Wrong comment!!! alias comment is missing");
                continue;
            }
            char tempToken[128] = "";
            int i;
            for(i = 1; i < argsCount-1; i++){
                strcat(tempToken,args[i]);
                if(i != argsCount-2) strcat(tempToken," ");
            }
            int len = strlen(tempToken);
            if(tempToken[0] != '"' || tempToken[len-1] != '"'){
                perror("Wrong comment!!! \" character is missing");
                continue;
            }
            memmove(tempToken,tempToken + 1, len);
            tempToken[len-2] = '\n';
            
            char tempAbbreviation[128];
            strcpy(tempAbbreviation,args[argsCount-1]);
            
            addAlias(&head,tempToken,tempAbbreviation);
            printf("Alias added succesfully.\n");
            continue;
        }
        
        /* unalias */
        if(args[0] != NULL && strcmp(args[0],"unalias") == 0) {
            if(args[1] == NULL){
                perror("Wrong comment!!! second argument of unalias is missing.\n");
                continue;
            }
            if(args[2] != NULL){
                perror("Wrong comment!!! third argument is unnecessary.\n");
                continue;
            }
            char aliasString2[128]; 
            strcpy(aliasString2,searchAlias(&head,args[1]));
            if(strcmp(aliasString2,"") == 0){
                fprintf(stderr,"Wrong comment!!! there is no alias named as %s\n",args[1]);
                continue;
            }
            printf("%d\n",deleteAlias(&head,args[1]));
            printf("Alias has been deleted\n");
            continue;
        }
        
        /* fg %num */
        if(args[0] != NULL && strcmp(args[0],"fg") == 0){
            if(args[1] == NULL){
                perror("Wrong comment!!! second argument is missing.\n");
                continue;
            }
            else if(args[1][0] != '%'){
                perror("Wrong comment!!! second argument is in wrong format.\n");
                continue;
            }
            else if(args[2] != NULL){
                perror("Wrong comment!!! third argument is unnecessary.\n");
                continue;
            }
            int procId = atoi(args[1]+1);
            int i;
            for(i = 0; i < MAX_BACKGROUND_PROCESS; i++){
                if(procId == backgroundProccesses[i]){
                    printf("[%d] process found, it is foreground process now.\n",procId);
                    foreground_pid = (pid_t)procId;
                    backgroundProccesses[i] = 0;
                    waitpid((pid_t)procId,NULL,0);
                    break;
                }
            }
            if(i >= MAX_BACKGROUND_PROCESS){
                fprintf(stderr,"Wrong comment!!! [%d] is not an id of a background process.\n",procId);
                continue;
            }
            continue;
        }
        
        /* exit */
        if(args[0] != NULL && strcmp(args[0], "exit")==0){
            if(args[1] != NULL){
                perror("Wrong comment!!! second argument is unnecessary.\n");
                continue;
            }
            int i;
            int doNotFinish = 0;
            for(i = 0; i < MAX_BACKGROUND_PROCESS; i++){
                if(backgroundProccesses[i] != 0){
                    fprintf(stderr,"There are background processes still running, please terminate them to terminate the shell program.\n");
                    doNotFinish = 1;
                    break;
                }
            }
            if(!doNotFinish){
                printf("Shell program is terminating...\n");
                exit(0);
            }
            continue;
        }
        
        if(args[0] == NULL){
			continue;
		}
        
        /* Creating new processes */
        pid_t childPid;
        childPid = fork();
        if(childPid == -1){
            perror("Error in fork");
            exit(1);
        }

        /* Parent */
        if(childPid > 0){
            if(background){
                int i;
                for(i = 0; i < MAX_BACKGROUND_PROCESS && backgroundProccesses[i] != 0; i++);
                if(i>=MAX_BACKGROUND_PROCESS){
                    fprintf(stderr,"You can create maximum %d background processes!!! This process created as foreground process.\n", MAX_BACKGROUND_PROCESS);
                    foreground_pid = childPid;
                    background = 0;
                }
                else{
                    backgroundProccesses[i] = childPid;
                    printf("background process is %d\n",childPid);
                }
            }
            else{
                foreground_pid = childPid;
            }
        }

        /* Child */
        if(childPid == 0){
            setpgid(0, 0);

            /* ====== I/O REDIRECTION ====== */
            int i = 0;
            while(args[i] != NULL){
                /* Input redirection: < file.in */
                if(strcmp(args[i], "<") == 0){
                    if(args[i+1] == NULL){
                        fprintf(stderr, "Missing input file for redirection\n");
                        exit(1);
                    }
                    int fd_in = open(args[i+1], O_RDONLY);
                    if(fd_in < 0){
                        perror("open for input redirection");
                        exit(1);
                    }
                    if(dup2(fd_in, STDIN_FILENO) < 0){
                        perror("dup2 for input redirection");
                        close(fd_in);
                        exit(1);
                    }
                    close(fd_in);

                    /* '<' and file.in'i argüman listesinden çıkar */
                    int j = i;
                    while(args[j+2] != NULL){
                        args[j] = args[j+2];
                        j++;
                    }
                    args[j] = NULL;
                    continue; /* Controll same index again */
                }
                /* Output redirection: >, >>, 2> */
                else if(strcmp(args[i], ">") == 0 ||
                        strcmp(args[i], ">>") == 0 ||
                        strcmp(args[i], "2>") == 0){

                    if(args[i+1] == NULL){
                        fprintf(stderr, "Missing output file for redirection\n");
                        exit(1);
                    }

                    int target_fd;
                    int flags;

                    if(strcmp(args[i], ">") == 0){
                        /* stdout truncate */
                        target_fd = STDOUT_FILENO;
                        flags = O_WRONLY | O_CREAT | O_TRUNC;
                    }
                    else if(strcmp(args[i], ">>") == 0){
                        /* stdout append */
                        target_fd = STDOUT_FILENO;
                        flags = O_WRONLY | O_CREAT | O_APPEND;
                    }
                    else { /* "2>" */
                        /* stderr truncate */
                        target_fd = STDERR_FILENO;
                        flags = O_WRONLY | O_CREAT | O_TRUNC;
                    }

                    int fd_out = open(args[i+1], flags, 0644);
                    if(fd_out < 0){
                        perror("open for output redirection");
                        exit(1);
                    }
                    if(dup2(fd_out, target_fd) < 0){
                        perror("dup2 for output redirection");
                        close(fd_out);
                        exit(1);
                    }
                    close(fd_out);

                    /* retrieve operator and file name from argument list */
                    int j = i;
                    while(args[j+2] != NULL){
                        args[j] = args[j+2];
                        j++;
                    }
                    args[j] = NULL;
                    continue; /* Controll same index again */
                }

                i++;
            }

            /* search comment in PATH and run it with execv */
            char* currentPath = strtok(cpyPath,":");
            char token[512];	
            do{
                strcpy(token,currentPath);
                strcat(token,"/");
                strcat(token,args[0]);
                if(access(token,X_OK) == 0){
                    if(!background){
                        execv(token, args);	
                    }
                    else{
                        int k = 0;
                        while(args[k] != NULL){
                            if(strcmp(args[k],"&") == 0){
                                args[k] = NULL;
                                break;
                            }
                            k++;
                        }
                        execv(token, args);
                    }
                }
            }
            while((currentPath = strtok(NULL,":")) != NULL);
            perror("Wrong comment!!!");
            exit(1);
        }

        if(background==0){
            waitpid(childPid, NULL, 0);
            foreground_pid = -1;
        }
            
    }
}

