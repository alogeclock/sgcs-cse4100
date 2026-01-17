#include "csapp.h"
#include <time.h>

#define MAX_CLIENT 256
#define ORDER_PER_CLIENT 5
#define STOCK_NUM 10
#define BUY_SELL_MAX 10

#define ONLY_SHOW 0
#define ONLY_BUY_SELL 1
#define MIX 2

int main(int argc, char **argv) 
{
	struct timeval start;	/* starting time */
	struct timeval end;	/* ending time */
  unsigned long e_usec;	/* elapsed microseconds */
	pid_t pids[MAX_CLIENT];
	int runprocess = 0, status, i;

	int clientfd;
	char *host, *port, buf[MAXLINE], tmp[3];
	rio_t rio;

	if (argc != 3) {
		fprintf(stderr, "usage: %s <host> <port>\n", argv[0]);
		exit(0);
	}

	FILE *fp;

	fp = fopen("elapsed_time.txt", "wt");
	if (fp == NULL) {
		fprintf(stderr, "file open error.\n");
		return -1;
	}

	host = argv[1];
	port = argv[2];

	for (int transaction_type = 0; transaction_type < 3; transaction_type++) {
		for (int num_client = 4; num_client <= 256; num_client *= 2) { // 클라이언트 개수 1, 2, 4, 8, 16, 32, 64, 128, 256
			for (int order_per_clients = 5; order_per_clients <= 20; order_per_clients *= 2) {
				runprocess = 0;
				gettimeofday(&start, 0);

				/*	fork for each client process	*/
				for (int i = 0; i < num_client; i++) {
					//wait(&state);
					pids[runprocess] = fork();

					if(pids[runprocess] < 0)
						return -1;
					/*	child process		*/
					else if(pids[runprocess] == 0){
						printf("child %ld\n", (long)getpid());

						clientfd = Open_clientfd(host, port);
						Rio_readinitb(&rio, clientfd);
						srand((unsigned int) getpid());

						for(i=0;i< order_per_clients;i++){
							int option = rand() % 3;
							int buysell = rand() % 2;
							
							if (transaction_type == ONLY_SHOW || (transaction_type == MIX && option == 0)){//show
								strcpy(buf, "show\n");
							}
							else if((transaction_type == ONLY_BUY_SELL && !buysell) ||(transaction_type == MIX && option == 1)){//buy
								int list_num = rand() % STOCK_NUM + 1;
								int num_to_buy = rand() % BUY_SELL_MAX + 1;//1~10

								strcpy(buf, "buy ");
								sprintf(tmp, "%d", list_num);
								strcat(buf, tmp);
								strcat(buf, " ");
								sprintf(tmp, "%d", num_to_buy);
								strcat(buf, tmp);
								strcat(buf, "\n");
							}
							else if((transaction_type == ONLY_BUY_SELL && buysell)|| (transaction_type == MIX && option == 2)){//sell
								int list_num = rand() % STOCK_NUM + 1; 
								int num_to_sell = rand() % BUY_SELL_MAX + 1;//1~10
								
								strcpy(buf, "sell ");
								sprintf(tmp, "%d", list_num);
								strcat(buf, tmp);
								strcat(buf, " ");
								sprintf(tmp, "%d", num_to_sell);
								strcat(buf, tmp);
								strcat(buf, "\n");
							}
						
							Rio_writen(clientfd, buf, strlen(buf));
							// Rio_readlineb(&rio, buf, MAXLINE);
							Rio_readnb(&rio, buf, MAXLINE);
							Fputs(buf, stdout);
						}

						Close(clientfd);
						exit(0);
					}
					runprocess++;
				}
				for(i=0;i<num_client;i++){
					waitpid(pids[i], &status, 0);
				}

				gettimeofday(&end, 0);		/* mark the end time */
				
				e_usec = ((end.tv_sec * 1000000) + end.tv_usec) - ((start.tv_sec * 1000000) + start.tv_usec);
				
				char type[1024];
				if (transaction_type == 0) strcpy(type, "ONLY_SHOW");
				else if (transaction_type == 1) strcpy(type, "ONLY_BUY_SELL");
				else strcpy(type, "MIX");

				fprintf(fp, "%d %d %d %s %lu\n", num_client, order_per_clients, STOCK_NUM, type, e_usec);

				fflush(fp);
			}
		}
	}

	fclose(fp);

	return 0;
}
