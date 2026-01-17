#include "csapp.h"
#define MAX_ITEM_COUNT 1024
#define NTHREADS       4
#define SBUFSIZE       16

#define BLACK          0
#define RED            1

/* @brief node for red black tree, to store stock items */
typedef struct item {
    // variables for stock data
    int id;
    int left_stock;
    int price;
    
    // variables for thread-based server
    int readcnt;
    sem_t readcnt_lock;
    sem_t write_lock;

    // variables for red-black tree
    int color;
    struct item *left, *right, *parent;
} item;

item* root = NULL;
int item_id[MAX_ITEM_COUNT]; // item_id (1 ~ MAX_ITEM_COUNT -)
int item_count = 0;

typedef struct sbuf_t {
  int *buf;        // circular buffer array
  int n;           // maximum number of slots
  int front;       // buf[(front+1)%n] is first item
  int rear;        // buf[rear%n] is last item
  sem_t mutex;     // protects accesses to buf
  sem_t slots;     // counts available slots
  sem_t items;     // counts available items
} sbuf_t;
volatile int client_count = 0;
sem_t client_count_lock;

sbuf_t sbuf; // shared buffer of connected descriptors

/* create an empty, bounded, shared FIFO buffer with n slots */
void sbuf_init(sbuf_t *sp, int n) {
  sp->buf = Calloc(n, sizeof(int));  // initializes n * 4 bytes as 0 
  sp->n = n;                         // buffer holds max of n items
  sp->front = sp->rear = 0;          // empty buffer iff front == rear
  Sem_init(&sp->mutex, 0, 1);        // binary semaphore for locking
  Sem_init(&sp->slots, 0, n);        // initially, buf has n empty slots
  Sem_init(&sp->items, 0, 0);        // initially, buf has zero data items
}

/* clean up buffer sp */
void sbuf_deinit(sbuf_t *sp) {
  Free(sp->buf);
}

/* insert item onto the rear of shared buffer sp */
void sbuf_insert(sbuf_t *sp, int item) {
  P(&sp->slots);                        // wait for available slots
  P(&sp->mutex);                        // lock the buffer
  sp->buf[(++sp->rear)%(sp->n)] = item; // insert the item
  V(&sp->mutex);                        // unlock the buffer
  V(&sp->items);                        // announce available item
}

/* remove and return the first item from buffer sp */
int sbuf_remove(sbuf_t *sp) {
  int item;
  P(&sp->items);                        // wait for available item
  P(&sp->mutex);                        // lock the buffer
  item = sp->buf[(++sp->front)%(sp->n)]; // remove the item
  V(&sp->mutex);                        // unlock the buffer
  V(&sp->slots);                        // announce available slot
  return item;
}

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

  x->readcnt = 0;
  Sem_init(&x->readcnt_lock, 0, 1);
  Sem_init(&x->write_lock, 0, 1);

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

    P(&item->readcnt_lock);
    item->readcnt++;
    if (item->readcnt == 1) 
      P(&item->write_lock);
    V(&item->readcnt_lock);

    sprintf(temp, "%d %d %d\n", item->id, item->left_stock, item->price);
    if (strlen(buf) + strlen(temp) < MAXLINE)
      strcat(buf, temp);
    else
      break;
      
    P(&item->readcnt_lock);
    item->readcnt--;
    if (item->readcnt == 0) 
      V(&item->write_lock);
    V(&item->readcnt_lock);

  }

  Rio_writen(connfd, buf, MAXLINE);
}

int item_update(int id, int count) {
  item *item = item_search(id);
  
  if (!item) {
    fprintf(stderr, "(item_update) item %d is not exist.\n", id);
    return -1;
  }
  P(&item->write_lock);
  
  if (item->left_stock + count < 0) {
    fprintf(stderr, "(item_update) left stock of %d is not enough.\n", id);
    V(&item->write_lock);
    return -2;
  }

  // client buys or sells some stock
  item->left_stock += count;
  V(&item->write_lock);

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

/* @brief stock.txt 파일에 주식 데이터 쓰기 연산 (클라이언트가 전부 종료했을 때 호출) */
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

void service(int connfd) {
  int n;
  char buf[MAXLINE], client_status[MAXLINE], server_status[MAXLINE], temp[256];
  rio_t rio;
  
  Rio_readinitb(&rio, connfd);
  while((n = Rio_readlineb(&rio, buf, MAXLINE)) > 0) {
    char *op, *next;
    fprintf(stdout, "Server received %d byte from client %d\n", n, connfd);

    if (n > 0 && buf[n-1] == '\n') buf[n-1] = '\0';
    op = __strtok_r(buf, " ", &next);
    if (op == NULL) continue;
    strcpy(server_status, op);

    if (!strcmp(op, "show")) {
      strcat(server_status, "\n");
      item_show(connfd);
      fputs(server_status, stdout);
      continue;
    } else if (!strcmp(op, "buy")) {
      int id = atoi(__strtok_r(NULL, " ", &next)), count = atoi(__strtok_r(NULL, " ", &next));
      sprintf(temp, " %d %d\n", id, count);
      strcat(server_status, temp);
      (item_update(id, -count) == 0) ? strcpy(client_status, "[buy] success\n") : strcpy(client_status, "Not enough left stock\n");
    } else if (!strcmp(op, "sell")) {
      int id = atoi(__strtok_r(NULL, " ", &next)), count = atoi(__strtok_r(NULL, " ", &next));
      sprintf(temp, " %d %d\n", id, count);
      strcat(server_status, temp);
      item_update(id, count);
      strcpy(client_status, "[sell] success\n");
    } else if (!strcmp(op, "exit")) {
      strcat(server_status, "\n");
      fputs(server_status, stdout);
      break;
    } else {
      strcat(server_status, "\n");
      strcpy(client_status, "invalid command\n");
    }
    
    fputs(server_status, stdout);
    Rio_writen(connfd, client_status, MAXLINE);
  }
}

void *thread(void *vargp) {
  Pthread_detach(pthread_self());
  while (1) {
    int connfd = sbuf_remove(&sbuf); // remove connfd from buffer
    fprintf(stdout, "client %d succesfully connected.\n", connfd);
      
    P(&client_count_lock);
    client_count++;
    V(&client_count_lock);

    service(connfd);                 // service client 
    Close(connfd);
      
    P(&client_count_lock);
    client_count--;
    if (client_count == 0) item_fwrite();
    V(&client_count_lock);
    
    fprintf(stdout, "client %d succesfully disconnected.\n", connfd);
  }
}

int main(int argc, char **argv)  {
  int listenfd, connfd;
  socklen_t clientlen;
  struct sockaddr_storage clientaddr;
  pthread_t tid;

  if (argc != 2) {
    fprintf(stderr, "usage: %s <port>\n", argv[0]);
    exit(0);
  }

  item_fread();
  Sem_init(&client_count_lock, 0, 1);
  listenfd = Open_listenfd(argv[1]);

  sbuf_init(&sbuf, SBUFSIZE);
  for (int i = 0; i < NTHREADS; i++)
    Pthread_create(&tid, NULL, thread, NULL);
  
  while (1) {
    clientlen = sizeof(struct sockaddr_storage);
    connfd = Accept(listenfd, (SA *) &clientaddr, &clientlen);
    if (connfd < 0) continue;
    sbuf_insert(&sbuf, connfd); // insert connfd in buffer
  }

  exit(0);
}