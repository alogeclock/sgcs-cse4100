#include "csapp.h"
#define MAX_ITEM_COUNT 1024
// #define THREAD_BASED_SERVER

/* @brief node for red black tree, to store stock items */
typedef struct item {
    // variables for stock data
    int id;
    int left_stock;
    int price;

    // variables for red-black tree
    int color;
    struct item *left, *right, *parent;
} item;

item* root = NULL;
int item_id[MAX_ITEM_COUNT]; // item_id (1 ~ MAX_ITEM_COUNT -)
int item_count = 0;
volatile int client_count;

typedef struct pool {
  int maxfd;                      // largest descriptor in read_set
  fd_set read_set;                // set of all active descriptors
  fd_set ready_set;               // subset of descriptors ready for reading
  int nready;                     // number of ready descriptors
  int maxi;                       // high water index into client array
  int clientfd[FD_SETSIZE];       // set of active descriptors
  rio_t clientrio[FD_SETSIZE];    // set of active read buffers
} pool;

/* @brief x의 right pointer가 x의 오른쪽 자식 y의 left subtree를 가리키도록 하고, x와 y의 자리를 바꾼다. */
void item_left_rotate(item *x) {
  // y is pointer of right child of x
  item *y = x->right;

  // x's right subtree becomes y's left subtree
  x->right = y->left;
  if (y->left != NULL)
    y->left->parent = x;

  // store y at the place of x (if x is root, y becomes root)
  y->parent = x->parent;
  if (x->parent == NULL) 
    root = y;
  else if (x == x->parent->left) 
    x->parent->left = y;
  else 
    x->parent->right = y;

  // x becomes left child of y
  y->left = x;
  x->parent = y;
}

/* @brief x의 left pointer가 x의 왼쪽 자식 y의 right subtree를 가리키도록 하고, x와 y의 자리를 바꾼다. */
void item_right_rotate(item *x) {
  // y is pointer of left child of x
  item *y = x->left;

  // x's left subtree becomes y's right subtree
  x->left = y->right;
  if (y->right != NULL)
    y->right->parent = x;

  // store y at the place of x (if x is root, y becomes root)
  y->parent = x->parent;
  if (x->parent == NULL)
    root = y;
  else if (x == x->parent->left)
    x->parent->left = y;
  else
    x->parent->right = y;

  // x becomes right child of y
  y->right = x;
  x->parent = y;
}

#define BLACK 0
#define RED 1

void item_fixup(item *x) {
  item *parent = NULL;
  item *grandparent = NULL;

  while (x != root && x->parent->color == RED) {
    parent = x->parent;
    grandparent = x->parent->parent;

    if (parent == grandparent->left) {
      item *uncle = grandparent->right;
      if (uncle && uncle->color == RED) {
        parent->color = BLACK;
        uncle->color = BLACK;
        grandparent->color = RED;
        x = grandparent;
      } 
      else {
        if (x == parent->right) {
          x = parent;
          item_left_rotate(x);
        }
        parent = x->parent; parent->color = BLACK;
        grandparent = x->parent->parent; grandparent->color = RED;
        item_right_rotate(grandparent);
      }
    }

    else {
      item *uncle = grandparent->left;
      if (uncle && uncle->color == RED) {
        parent->color = BLACK;
        uncle->color = BLACK;
        grandparent->color = RED;
        x = grandparent;
      } 
      else {
        if (x == parent->left) {
          x = parent;
          item_right_rotate(x);
        }
        parent = x->parent; parent->color = BLACK;
        grandparent = x->parent->parent; grandparent->color = RED;
        item_left_rotate(grandparent);
      }
    }
  }
  root->color = BLACK;
}

/* @brief 주식 노드 삽입 */
void item_insert(int id, int left_stock, int price) {
  item *x = Malloc(sizeof(item));

  x->id = id;
  x->left_stock = left_stock;
  x->price = price;
  x->color = RED;
  x->left = x->right = x->parent = NULL;

  item *y = NULL, *z = root;

  // search the place where x will be inserted
  while (z != NULL) {
    y = z;
    if (x->id < z->id)
      z = z->left;
    else
      z = z->right;
  }
  x->parent = y;
  
  // initialize parent of x
  if (y == NULL) 
    root = x;
  else if (x->id < y->id)
    y->left = x;
  else
    y->right = x;
  
  item_fixup(x);
}

item *item_search(int id) {
  item *x = root;
  while (x && x->id != id)
    x = (id < x->id) ? x->left : x->right;
  return x;
}

void item_show(int connfd) {
  char buf[MAXLINE] = "";
  char temp[256];

  for (int i = 1; i <= item_count; i++) {
    item* item = item_search(item_id[i]);
    sprintf(temp, "%d %d %d\n", item->id, item->left_stock, item->price);
    if (strlen(buf) + strlen(temp) < MAXLINE)
      strcat(buf, temp);
    else
      break;
  }

  Rio_writen(connfd, buf, MAXLINE);
}

int item_update(int id, int count) {
  item *item = item_search(id);
  
  if (!item) {
    fprintf(stderr, "(item_update) item %d is not exist.\n", id);
    return -1;
  }

  if (item->left_stock + count < 0) {
    fprintf(stderr, "(item_update) left stock of %d is not enough.\n", id);
    return -2;
  }

  // client buys or sells some stock
  item->left_stock += count;

  return 0;
}

/* @brief stock.txt 파일에서 주식 데이터를 입력받아 트리 생성 (프로그램 시작 시 호출) */
int item_fread() {
  FILE *fp;
  int id, left_stock, price;
  
  fp = fopen("stock.txt", "rt");
  if (fp == NULL) {
    fprintf(stderr, "(item_fread) file open error.\n");
    return -1;
  }
  
  while (fscanf(fp, "%d %d %d", &id, &left_stock, &price) != EOF) {
    item_insert(id, left_stock, price);
    item_count++;
    item_id[item_count] = id;
  }

  fclose(fp);

  return 0;
}

/* @biref stock.txt 파일에 주식 데이터 쓰기 연산 (클라이언트가 전부 종료했을 때 호출) */
int item_fwrite() {
  FILE *fp;

  fp = fopen("stock.txt", "wt");
  if (fp == NULL) {
    fprintf(stderr, "(item_fwrite) file open error.\n");
    return -1;
  }
  
  for (int i = 1; i <= item_count; i++) {
    item* item = item_search(item_id[i]);
    if (item == NULL) {
      fprintf(stderr, "(item_fwrite) item %d is not found.\n", item_id[i]);
      fclose(fp);
      return -1;
    }
    fprintf(fp, "%d %d %d\n", item->id, item->left_stock, item->price);
  }
  
  fclose(fp);
  return 0;
}

void init_pool(int listenfd, pool *p) {
  // initially, there are no connected descriptors
  int i;
  p->maxi = -1;
  for (i = 0; i < FD_SETSIZE; i++) {
    p->clientfd[i] = -1;
  }

  // initially, listenfd is only member of select read set
  p->maxfd = listenfd;
  FD_ZERO(&(p->read_set));
  FD_SET(listenfd, &(p->read_set));
}

void add_client(int connfd, pool *p) {
  int i;
  p->nready--;
  for (i = 0; i < FD_SETSIZE; i++) {
    if (p->clientfd[i] < 0) {
      // add connected descriptor to the pool
      p->clientfd[i] = connfd;
      Rio_readinitb(&p->clientrio[i], connfd);

      // add the descriptor to descriptor set
      FD_SET(connfd, &p->read_set);

      if (connfd > p->maxfd)
        p->maxfd = connfd;
      if (i > p->maxi)
        p-> maxi = i;

      client_count++;

      fprintf(stdout, "client %d succesfully connected.\n", connfd);
      break;
    }
  }

  if (i == FD_SETSIZE) { // couldn't find an empty slot
    app_error("add_client error: Too many clients");
  }
}

void check_client(pool *p) {
  int i, connfd, n;
  char buf[MAXLINE], status[MAXLINE] = "";
  rio_t rio;

  for (i = 0; (i <= p->maxi) && (p->nready > 0); i++) {
    connfd = p->clientfd[i];
    rio = p->clientrio[i];

    if ((connfd > 0) && (FD_ISSET(connfd, &(p->ready_set)))) {
      p->nready--;
      if ((n = Rio_readlineb(&rio, buf, MAXLINE)) != 0) {
        fprintf(stdout, "Server received %d byte from client %d\n", n, connfd);

        if (n > 0 && buf[n-1] == '\n') buf[n-1] = '\0';
        char *op = strtok(buf, " ");
        if (op == NULL) continue;
        fputs(op, stdout);

        if (!strcmp(op, "show")) {
          fprintf(stdout, "\n");
          item_show(connfd);
          continue;
        } else if (!strcmp(op, "buy")) {
          int id = atoi(strtok(NULL, " ")), count = atoi(strtok(NULL, " "));
          fprintf(stdout, " %d %d\n", id, count);
          (item_update(id, -count) == 0) ? strcpy(status, "[buy] success\n") : strcpy(status, "Not enough left stock\n");
        } else if (!strcmp(op, "sell")) {
          int id = atoi(strtok(NULL, " ")), count = atoi(strtok(NULL, " "));
          fprintf(stdout, " %d %d\n", id, count);
          item_update(id, count);
          strcpy(status, "[sell] success\n");
        } else if (!strcmp(op, "exit")) {  
          Close(connfd);
          FD_CLR(connfd, &(p->read_set));
          p->clientfd[i] = -1;
          fprintf(stdout, "client %d succesfully disconnected.\n", connfd);
          client_count--;
          if (!client_count) item_fwrite();
          break;
        } else {
          strcpy(status, "invalid command\n");
        }
        Rio_writen(connfd, status, MAXLINE);
      } else {
        // EOF detected, remove descriptor from pool
        Close(connfd);
        FD_CLR(connfd, &(p->read_set));
        p->clientfd[i] = -1;
        fprintf(stdout, "client %d succesfully disconnected.\n", connfd);

        client_count--;
        if (!client_count) item_fwrite();
        fprintf(stdout, "\n");
      }
    }
  }
}

int main(int argc, char **argv)  {
  int listenfd, connfd;
  socklen_t clientlen;
  struct sockaddr_storage clientaddr;
  static pool pool;

  if (argc != 2) {
    fprintf(stderr, "usage: %s <port>\n", argv[0]);
    exit(0);
  }

  item_fread();

  listenfd = Open_listenfd(argv[1]);
  init_pool(listenfd, &pool);
  while (1) {
    pool.ready_set = pool.read_set;
    pool.nready = Select(pool.maxfd+1, &(pool.ready_set), NULL, NULL, NULL);

    // if listening descriptor ready, add new client to pool
    if (FD_ISSET(listenfd, &(pool.ready_set))) {
      clientlen = sizeof(struct sockaddr_storage);
      connfd = Accept(listenfd, (SA *)&clientaddr, &clientlen);
      add_client(connfd, &pool);
    }

    check_client(&pool);
  }
  exit(0);
}