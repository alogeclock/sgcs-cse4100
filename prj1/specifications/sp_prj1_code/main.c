#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <assert.h>

#include "list.h"
#include "hash.h"
#include "bitmap.h"

#define CMDLINE_LENGTH 200
#define MAX_OPERATIONS 10
#define MAX_LIST 10
#define MAX_HASHES 10
#define MAX_BITMAPS 10

bool get_boolean(char* op) {
  return strcmp(op, "true") == 0;
}

void print_boolean(bool b) {
  b ? printf("true\n") : printf("false\n");
}

int main() {
  srand((unsigned)time(NULL)); // set arbitrary seed value for random number
  char cmd[CMDLINE_LENGTH];
  struct list lists[MAX_LIST];
  struct hash hashes[MAX_HASHES];
  struct bitmap *bitmaps[MAX_BITMAPS];

  while (true) {
    fgets(cmd, CMDLINE_LENGTH, stdin);
    cmd[strlen(cmd) - 1] = '\0'; // removes '\n'

    // tokenize operations
    char *op[MAX_OPERATIONS];
    op[0] = strtok(cmd, " ");
    for (int i = 1; i < MAX_OPERATIONS; i++) {
      op[i] = strtok(NULL, " ");
      if (op[i] == NULL) break;
    }

    // first operation
    if (op[0] == NULL) continue;
    else if (strcmp(op[0], "quit") == 0) break;

    /* ------------------------------------------------------ */
    /*  universal functions (create, delete, dumpdata, etc.)  */
    /* ------------------------------------------------------ */

    else if (strcmp(op[0], "create") == 0) {
      assert(op[1] != NULL && op[2] != NULL);
      int idx = op[2][strlen(op[2]) - 1] - '0'; // calculate index

      if (strcmp(op[1], "list") == 0) {
        list_init(&lists[idx]);
      }
      else if (strcmp(op[1], "hashtable") == 0) {
        hash_init(&hashes[idx], hash_hash, hash_less, NULL);
      }
      else if (strcmp(op[1], "bitmap") == 0) {
        bitmaps[idx] = bitmap_create(atoi(op[3]));
      }
    }
    
    // calculate index
    assert(op[1] != NULL);
    int idx = op[1][strlen(op[1]) - 1] - '0';

    if (strcmp(op[0], "delete") == 0) {
      if (strncmp(op[1], "bm", 2) == 0) {
        bitmap_destroy(bitmaps[idx]);
      }
      else if (strncmp(op[1], "list", 4) == 0) {
        list_destroy(&lists[idx]);
      }
      else if (strncmp(op[1], "hashtable", 9) == 0) {
        hash_destroy(&hashes[idx], hash_free);
      }
    }

    else if (strcmp(op[0], "dumpdata") == 0)  {
      if (strncmp(op[1], "bm", 2) == 0) {
        bitmap_print(bitmaps[idx]);
      }
      else if (strncmp(op[1], "list", 4) == 0) {
        list_print(&lists[idx], true);
      }
      else if (strncmp(op[1], "hash", 4) == 0) {
        hash_print(&hashes[idx]);
      }
    }
    
    /* ------------------------------------------------------ */
    /*                     list functions                     */
    /* ------------------------------------------------------ */

    else if (strcmp(op[0], "list_front") == 0) {
      int data = list_entry(list_front(&lists[idx]), struct list_item, elem)->data;
      printf("%d\n", data);
    }
    else if (strcmp(op[0], "list_back") == 0) {
      int data = list_entry(list_back(&lists[idx]), struct list_item, elem)->data;
      printf("%d\n", data);
    }
    else if (strcmp(op[0], "list_push_back") == 0) {
      struct list_item *item = (struct list_item*)malloc(sizeof(struct list_item));
      item->data = atoi(op[2]);
      list_push_back(&lists[idx], &item->elem);
    }
    else if (strcmp(op[0], "list_push_front") == 0) {
      struct list_item *item = (struct list_item*)malloc(sizeof(struct list_item));
      item->data = atoi(op[2]);
      list_push_front(&lists[idx], &item->elem);
    }
    else if (strcmp(op[0], "list_pop_back") == 0) {
      list_pop_back(&lists[idx]);
    }
    else if (strcmp(op[0], "list_pop_front") == 0) {
      list_pop_front(&lists[idx]);
    }
    else if (strcmp(op[0], "list_insert") == 0) {
      struct list_elem *before = list_index(&lists[idx], atoi(op[2]));
      struct list_item *item = (struct list_item*)malloc(sizeof(struct list_item));
      item->data = atoi(op[3]);
      list_insert(before, &item->elem);
    }
    else if (strcmp(op[0], "list_insert_ordered") == 0) {
      struct list_item *item = (struct list_item*)malloc(sizeof(struct list_item));
      item->data = atoi(op[2]);
      list_insert_ordered(&lists[idx], &item->elem, list_less, NULL);
    }
    else if (strcmp(op[0], "list_remove") == 0) {
      struct list_elem *item = list_index(&lists[idx], atoi(op[2]));
      list_remove(item);
    }
    else if (strcmp(op[0], "list_empty") == 0) {
      print_boolean(list_empty(&lists[idx]));
    }
    else if (strcmp(op[0], "list_size") == 0) {
      printf("%zu\n", list_size(&lists[idx]));
    }
    else if (strcmp(op[0], "list_max") == 0) {
      struct list_elem *max_elem = list_max(&lists[idx], list_less, NULL);
      int data = list_entry(max_elem, struct list_item, elem)->data;
      printf("%d\n", data);
    }
    else if (strcmp(op[0], "list_min") == 0) {
      struct list_elem *min_elem = list_min(&lists[idx], list_less, NULL);
      int data = list_entry(min_elem, struct list_item, elem)->data;
      printf("%d\n", data);
    }
    else if (strcmp(op[0], "list_reverse") == 0) {
      list_reverse(&lists[idx]);
    }
    else if (strcmp(op[0], "list_shuffle") == 0) {
      list_shuffle(&lists[idx]);
    }
    else if (strcmp(op[0], "list_sort") == 0) {
      list_sort(&lists[idx], list_less, NULL);
    }
    else if (strcmp(op[0], "list_splice") == 0) {
      // ex) list_splice list0 2 list1 1 4
      // list_splice(a, b, c), a: list0[2] b: = list1[1] c: list1[3],
      int dup_idx = op[3][strlen(op[1]) - 1] - '0'; // 복사되는 리스트의 idx
      struct list_elem *before = list_index(&lists[idx], atoi(op[2]));
      struct list_elem *first = list_index(&lists[dup_idx], atoi(op[4]));
      struct list_elem *last = list_index(&lists[dup_idx], atoi(op[5]));
      list_splice(before, first, last);
    }
    else if (strcmp(op[0], "list_swap") == 0) {
      list_swap(list_index(&lists[idx], atoi(op[2])), list_index(&lists[idx], atoi(op[3])));
    }
    else if (strcmp(op[0], "list_unique") == 0) {
      if (op[2] == NULL)
        list_unique(&lists[idx], NULL, list_less, NULL);
      else if (op[2] != NULL) {
        int dup = op[2][strlen(op[2]) - 1] - '0';
        list_unique(&lists[idx], &lists[dup], list_less, NULL);
      }
    }

    /* ------------------------------------------------------ */
    /*                     hash functions                     */
    /* ------------------------------------------------------ */

    else if (strcmp(op[0], "hash_insert") == 0) {
      struct hash_elem *elem = (struct hash_elem*)malloc(sizeof(struct hash_elem));
      elem->data = atoi(op[2]);
      hash_insert(&hashes[idx], elem);
    }
    else if (strcmp(op[0], "hash_delete") == 0) {
      struct hash_elem *elem = (struct hash_elem*)malloc(sizeof(struct hash_elem));
      elem->data = atoi(op[2]);

      hash_delete(&hashes[idx], elem);
      free(elem);
    }
    else if (strcmp(op[0], "hash_replace") == 0) {
      struct hash_elem *elem = (struct hash_elem*)malloc(sizeof(struct hash_elem));
      elem->data = atoi(op[2]);

      struct hash_elem *replaced_elem = hash_replace(&hashes[idx], elem);
      free(replaced_elem);
    }
    else if (strcmp(op[0], "hash_find") == 0) {
      struct hash_elem *elem = (struct hash_elem*)malloc(sizeof(struct hash_elem));
      elem->data = atoi(op[2]);

      struct hash_elem *found = hash_find(&hashes[idx], elem);
      if (found != NULL) printf("%d\n", found->data);
      free(elem);
    }
    else if (strcmp(op[0], "hash_apply") == 0) {
      if (strcmp(op[2], "square") == 0) hash_apply(&hashes[idx], hash_square);
      else if (strcmp(op[2], "triple") == 0) hash_apply(&hashes[idx], hash_triple);
    }
    else if (strcmp(op[0], "hash_size") == 0) {
      printf("%zu\n", hash_size(&hashes[idx]));
    }
    else if (strcmp(op[0], "hash_empty") == 0) {
      print_boolean(hash_empty(&hashes[idx]));
    }
    else if (strcmp(op[0], "hash_clear") == 0) {
      hash_clear(&hashes[idx], hash_free);
    }

    /* ------------------------------------------------------ */
    /*                    bitmap functions                    */
    /* ------------------------------------------------------ */
    else if (strcmp(op[0], "bitmap_mark") == 0) {
      bitmap_mark(bitmaps[idx], atoi(op[2]));
    }
    else if (strcmp(op[0], "bitmap_flip") == 0) {
      bitmap_flip(bitmaps[idx], atoi(op[2]));
    }
    else if (strcmp(op[0], "bitmap_test") == 0) {
      print_boolean(bitmap_test(bitmaps[idx], atoi(op[2])));
    }
    else if (strcmp(op[0], "bitmap_set") == 0) {
      bitmap_set(bitmaps[idx], atoi(op[2]), get_boolean(op[3]));
    }
    else if (strcmp(op[0], "bitmap_set_all") == 0) {
      bitmap_set_all(bitmaps[idx], get_boolean(op[2]));
    }
    else if (strcmp(op[0], "bitmap_reset") == 0) {
      bitmap_reset(bitmaps[idx], atoi(op[2]));
    }
    else if (strcmp(op[0], "bitmap_all") == 0) {
      print_boolean(bitmap_all(bitmaps[idx], atoi(op[2]), atoi(op[3])));
    }
    else if (strcmp(op[0], "bitmap_any") == 0) {
      print_boolean(bitmap_any(bitmaps[idx], atoi(op[2]), atoi(op[3])));
    }
    else if (strcmp(op[0], "bitmap_none") == 0) {
      print_boolean(bitmap_none(bitmaps[idx], atoi(op[2]), atoi(op[3])));
    }
    else if (strcmp(op[0], "bitmap_contains") == 0) {
      print_boolean(bitmap_contains(bitmaps[idx], atoi(op[2]), atoi(op[3]), get_boolean(op[4])));
    }
    else if (strcmp(op[0], "bitmap_count") == 0) {
      printf("%zu\n", bitmap_count(bitmaps[idx], atoi(op[2]), atoi(op[3]), get_boolean(op[4])));
    }
    else if (strcmp(op[0], "bitmap_dump") == 0) {
      bitmap_dump(bitmaps[idx]);
    }
    else if (strcmp(op[0], "bitmap_expand") == 0) {
      bitmaps[idx] = bitmap_expand(bitmaps[idx], atoi(op[2]));
    }
    else if (strcmp(op[0], "bitmap_scan_and_flip") == 0) {
      printf("%zu\n", bitmap_scan_and_flip(bitmaps[idx], atoi(op[2]), atoi(op[3]), get_boolean(op[4])));
    }
    else if (strcmp(op[0], "bitmap_scan") == 0) {
      printf("%zu\n", bitmap_scan(bitmaps[idx], atoi(op[2]), atoi(op[3]), get_boolean(op[4])));
    }
    else if (strcmp(op[0], "bitmap_set_multiple") == 0) {
      bitmap_set_multiple(bitmaps[idx], atoi(op[2]), atoi(op[3]), get_boolean(op[4]));
    }
    else if (strcmp(op[0], "bitmap_size") == 0) {
      printf("%zu\n", bitmap_size(bitmaps[idx]));
    }
  }
}