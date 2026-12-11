#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <errno.h>

#define MAX_LINE 1024
#define MAX_ARGS 64

int parse_command(char *input, char *args[]);
int handle_builtin(char *args[]);
void execute_command(char *args[], int background);
void execute_redirect(char *args[]);
void execute_pipe(char *args[]);
void reap_background(void);

int main(void) {
	char input[MAX_LINE];
	char *args[MAX_ARGS];
	while (1) {				   			//runs the shell continuosly		
		reap_background();					//cleans up finished processes
		printf("minishell> ");					//Displays the prompt
		fflush(stdout);						//displays the prompt immediately
		if (fgets(input, sizeof(input), stdin) == NULL)		//reads input from user and checks input
			break;
		input[strcspn(input, "\n")] = '\0';			//removes newline character from input
		int argc = parse_command(input, args);			//calls parse command to split user input into arguments 
		if (argc == 0) continue;				//checks for empty argument, if empty return to beginning
		int background = 0, has_pipe = 0, has_redirect = 0;
		int pipe_count = 0, redirect_count = 0, invalid = 0;
		/* TODO: detect and remove trailing &, validate syntax.
		Reject unsupported combinations before dispatch. */
		for (int i = 0; i < argc; i++) { //Syntax validation loop
            if (strcmp(args[i], "&") == 0) { //Checks for background
                if (i != argc - 1) {
                    fprintf(stderr, "Rejected: invalid & placement.\n");
                    invalid = 1;
                    break;
                }
                background = 1;
                args[i] = NULL;
                break;
            }
            if (strcmp(args[i], "|") == 0) { //Checks for pipe
                if (i == 0 || i == argc - 1 || args[i - 1] == NULL || args[i + 1] == NULL) {
                    fprintf(stderr, "Rejected: invalid pipe syntax.\n");
                    invalid = 1;
                    break;
                }
                has_pipe = 1;
                pipe_count++;
            }
            if (strcmp(args[i], ">") == 0 ||
                strcmp(args[i], "<") == 0 ||
                strcmp(args[i], ">>") == 0) { //Checks for redirect
                if (i == 0 || i == argc - 1 || args[i - 1] == NULL || args[i + 1] == NULL) {
                    fprintf(stderr, "Rejected: missing command or file name.\n");
                    invalid = 1;
                    break;
                }
                has_redirect = 1;
                redirect_count++;
            }
            if (pipe_count > 1 || redirect_count > 1 ||
                (has_pipe && has_redirect) ||
                (background && (has_pipe || has_redirect))) { //Checks for multiple operators
                fprintf(stderr, "Rejected: unsupported operator combination.\n");
                invalid = 1;
                break;
            }
        }
        if (background && (has_pipe || has_redirect)){
            fprintf(stderr, "Rejected: cannot run operators in the background.\n");
            continue;
        }
		if (invalid) continue;
		if (handle_builtin(args)) continue;
		if (has_pipe) execute_pipe(args);
		else if (has_redirect) execute_redirect(args);
		else execute_command(args, background);
		}
		return 0;
}

int parse_command(char *input, char *args[]) {
	int count = 0;
	char *token = strtok(input, " \t");
	while (token != NULL && count < MAX_ARGS - 1) {
		args[count++] = token;
		token = strtok(NULL, " \t");
	}
	args[count] = NULL;
	return count;
 }

int handle_builtin(char *args[]) {
	if (strcmp(args[0], "exit") == 0) exit(0);				//if the token says "exit" it terminates the shell
	/* TODO: implement cd and help; return 1 if handled. */
	if (strcmp(args[0], "cd") == 0) {
		//store the destination directory
		char *path = (args[1]);	
		//if no directory is specified, use home
		if (path == NULL) {
			path = getenv("HOME");
		}
		//check if home is free
		if (path == NULL) {
			fprintf(stderr, "cd: HOME  is not set\n"); 
		}
		//attempt to change directory
		else if (chdir(path) == -1) {
			perror("cd");	
		}

		return 1;		
	}
	//built in help command that displays information about application
	if (strcmp(args[0], "help") == 0) {
		printf("MiniShell Commands:\n"
			"cd [directory]		Change directory\n"
			"help			Display available commands\n"
			"exit 			Terminate the shell\n"
			"\nSupported Operators:\n"
			"|			Pipe output of one command into another\n"
			"<			Redirect standard input from a file\n"
			">			Redirect standard output to a file (overwrite)\n"
			">>			Redirect standard output to a file (append)\n"
			"&			Background execution\n"			
		);

		return 1;
	}
	//command is not a built in
	return 0;
}   

void execute_command(char *args[], int background) {
	 /* TODO: fork, execvp, handle errors, wait for foreground
	child or print background PID. */
	pid_t pid = fork();
	
	if (pid < 0) {			//fork failed

		perror("fork");
		return;
	}
	else if(pid == 0) { 		//child process

		//execute the requested command
		execvp(args[0], args);
		
		//reached if execution fails
		perror("execvp");
		_exit(127);
	}
	else {				//parent process			
		
		if (background) {	//checks to see if user used ampersand
					
			printf("Background PID: %ld\n", (long)pid);	//prints process id of background program
		}	
		else {
			//wait for the foreground process
			while (waitpid(pid, NULL, 0) == -1) {		//waitpid waits for child process to finish, the while loop retrues the waiting process if it fails due to interrupt
				if (errno != EINTR) {			//if the error is anything beside interrupt (EINTR) print error and exit waiting process
					perror("waitpid");
					break;
				}
			}
		}
	}
}

void execute_redirect(char *args[]) {
	/* TODO: locate operator and filename; fork; open file;
	dup2 to stdin or stdout; close; execvp; waitpid. */
	int operator_index = -1;

	for (int i = 0; args[i] != NULL; i++) {
		if (strcmp(args[i], ">") == 0 || 
		strcmp(args[i], "<") == 0 ||
		strcmp(args[i], ">>") == 0) {
			operator_index = i; //finds operator's index
			break;
		}
	}

	char *operator = args[operator_index]; //stores operator and removes it from args[]
	args[operator_index] = NULL;

	char *file_name = args[operator_index + 1]; //stores file name

	pid_t pid = fork();

	if (pid < 0) { //fork failed
		perror("fork");
		return;
	}

	if (pid == 0) { //child process
		int file_descriptor = -1;

		if (strcmp(operator, "<") == 0) {
			file_descriptor = open(file_name, O_RDONLY); //read from file
		}
		else if (strcmp(operator, ">>") == 0) {
			file_descriptor = open(file_name, O_WRONLY | O_CREAT | O_APPEND, 0644); //append to file
		}
		else if (strcmp(operator, ">") == 0) {
			file_descriptor = open(file_name, O_WRONLY | O_CREAT | O_TRUNC, 0644); //replace file's data
		}

		if (file_descriptor == -1) {
			perror("file not opened successfully");
			_exit(1);
		}

		if (dup2(file_descriptor, strcmp(operator, "<") == 0 ? STDIN_FILENO : STDOUT_FILENO) == -1) {
			perror("dup2");
			close(file_descriptor);
			_exit(1);
		}

		if (close(file_descriptor) == -1) {
			perror("file not closed successfully");
			_exit(1);
		}

		execvp(args[0], args); //executes command

		if (errno == ENOENT) {
			fprintf(stderr, "%s: command not found\n", args[0]);
		}
		else {
			perror("execvp");
		}
		_exit(127);
	}

	while (waitpid(pid, NULL, 0) == -1) { //waitpid waits for child process to finish, the while loop retrues the waiting process if it fails due to interrupt
				if (errno != EINTR) { //if the error is anything beside interrupt (EINTR) print error and exit waiting process
					perror("waitpid");
					break;
				}
			}
}

void execute_pipe(char *args[]) {
    /* TODO: split arguments; pipe; fork two children;
    connect stdout and stdin; close unused descriptors;
    execvp both commands; parent waits for both. */

    /* split arguments*/
    int i = 0;
    while (strcmp(args[i], "|") != 0)
        i++;
    args[i] = NULL;
    char **left = args;
    char **right = &args[i + 1];

    /*pipe*/
    int fd[2];
    if (pipe(fd) == -1) {
        perror("execute_pipe(): pipe");
        return;
    }

    /* fork two children; connect stdout and stdin*/
    pid_t pid1 = fork(); /* first child*/
    if (pid1 == -1) {
        perror("execute_pipe(): fork");
        close(fd[0]);
        close(fd[1]);
        return;
    }

    if (pid1 == 0) { /*stdout - write side of the pipe*/
    	if (dup2(fd[1], STDOUT_FILENO) == -1) {
            perror("execute_pipe(): write dup2");
            _exit(1);
        }
        /* close unused descriptors*/
        close(fd[0]);
        close(fd[1]);
        /* execvp both commands*/
        execvp(left[0], left);

        perror("execute_pipe(): left");
    }

    pid_t pid2 = fork(); /*second child*/
    if (pid2 == -1) {
        perror("execute_pipe(): fork");
        close(fd[0]);
        close(fd[1]);
        waitpid(pid1, NULL, 0);
        return;
    }

    if (pid2 == 0) { /*stdin - read side of pipe*/
        if (dup2(fd[0], STDIN_FILENO) == -1) {
            perror("execute_pipe(): read dup2");
            _exit(1);
        }
        /* close unused descriptors*/
        close(fd[0]);
        close(fd[1]);
        /* execvp both commands*/
        execvp(right[0], right);

        perror("execute_pipe(): right");
        _exit(127);
    }
        /*parents wait for both*/
    close(fd[0]);
    close(fd[1]);

    while (waitpid(pid1, NULL, 0) == -1 && errno == EINTR);
    while (waitpid(pid2, NULL, 0) == -1 && errno == EINTR);
}

void reap_background(void) {
    /* TODO: use waitpid with WNOHANG in a loop. */
    /*Declare variables*/
    int status;
    pid_t pid;
    /*use waitpid with wnohang in a loop*/
    while ((pid = waitpid(-1, &status, WNOHANG)) > 0)
        printf("[%d] done\n", (int)pid);
    /*pid == 0: children still running; -1: none left*/
}