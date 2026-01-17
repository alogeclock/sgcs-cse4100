#include "mm.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "memlib.h"

/*********************************************************
 * NOTE TO STUDENTS: Before you do anything else, please
 * provide your information in the following struct.
 ********************************************************/
team_t team = {
    /* Your student ID */
    "20191150",
    /* Your full name*/
    "Hyeongil Jeon",
    /* Your email address */
    "alogeclock@gmail.com",
};

#define WSIZE 4                                         // word size (4 bytes)
#define DSIZE 8                                         // double word size (8 bytes)
#define CHUNKSIZE (1 << 12)                             // initial heap size (4096 bytes)

#define ALIGN(size) (((size) + (DSIZE - 1)) & ~0x7)
#define MAX(x, y) ((x) > (y) ? (x) : (y))               // x, y 중 큰 값
#define MIN(x, y) ((x) < (y) ? (x) : (y))               // x, y 중 작은 값
#define PACK(size, alloc) ((size) | (alloc))            // size, alloc 값을 한 word로 묶음 (header, footer에 저장할 때 사용)
#define GET(p) (*(unsigned int *)(p))                   // p 위치의 4byte 값 읽기
#define PUT(p, val) (*(unsigned int *)(p) = (unsigned int)(val))      // p 위치에 4byte val 값 쓰기

#define GET_SIZE(p) (GET(p) & ~0x7)                     // 포인터 p 위치에서 크기 확인
#define GET_ALLOC(p) (GET(p) & 0x1)                     // 포인터 p 위치에서 할당 여부 확인

#define HDRP(bp) ((char *)(bp) - (WSIZE))                          // 블록 포인터 bp의 header 주소 계산
#define FTRP(bp) ((char *)(bp) + GET_SIZE(HDRP(bp)) - (DSIZE))     // 블록 포인터 bp의 footer 주소 계산
#define NEXT_BLKP(bp) ((char *)(bp) + GET_SIZE(((char *)(bp) - WSIZE)))  // 블록 포인터 bp의 다음 포인터 주소 계산
#define PREV_BLKP(bp) ((char *)(bp) - GET_SIZE(((char *)(bp) - DSIZE)))  // 블록 포인터 bp의 이전 포인터 주소 계산

#define PREV_PTR(ptr) ((char*)(ptr) + WSIZE)
#define NEXT_PTR(ptr) ((char*)(ptr))
#define PREV_NODE(ptr) (*(char**)(PREV_PTR(ptr)))
#define NEXT_NODE(ptr) (*(char**)(ptr))

void *listp = NULL; // free list global pointer

static void *extend_heap(size_t size); 
void list_insert(void *p, size_t size);
void list_remove(void *p);
static void *place(void *bp, size_t asize);
static void *coalesce(void *bp);

/* @brief initialize the malloc package.*/
int mm_init(void) {
  char *heap_initp;
  listp = NULL;
  
  // free list pointer에 prologue block, epilogue block을 할당한다.
  if ((heap_initp = mem_sbrk(4 * WSIZE)) == (void*)-1)
    return -1;

  PUT(heap_initp, 0);                 // 정렬 패딩(alignment padding)
  PUT(heap_initp + WSIZE, PACK(DSIZE, 1)); // prologue block header
  PUT(heap_initp + 2 * WSIZE, PACK(DSIZE, 1)); // prologue block footer
  PUT(heap_initp + 3 * WSIZE, PACK(0, 1));     // epilogue block header

  if (extend_heap(CHUNKSIZE / WSIZE) == NULL)
    return -1;

  return 0;
}

/** 
 * @brief 기존 에필로그 헤더 바로 뒤에 free block 1개를 생성한 뒤 반환한다.
 */
static void *extend_heap(size_t words) {
  void *bp;
  size_t size = ALIGN(words);

  // 기존 에필로그 헤더 바로 뒤에 size 크기의 블록 삽입
  if ((long)(bp = mem_sbrk(size)) == -1)
    return NULL;

  PUT(HDRP(bp), PACK(size, 0));         // free block header 초기화
  PUT(FTRP(bp), PACK(size, 0));         // free block footer 초기화
  PUT(HDRP(NEXT_BLKP(bp)), PACK(0, 1)); // epilogue block header 초기화

  list_insert(bp, size);
  return coalesce(bp);
}

/**
 * @brief payload 영역에 next_ptr, prev_ptr을 저장해 free list에 삽입한다.
 */
void list_insert(void *p, size_t size) {
  void *prev = NULL, *next = listp;

  //  free list를 작은 블록부터 first-fit 방식으로 탐색, 오름차순 정렬되도록 삽입
  while ((next != NULL) && (size > GET_SIZE(HDRP(next)))) {
    prev = next;
    next = NEXT_NODE(next);
  }

  // 이전 노드, 다음 노드 위치를 p에 저장 (NULL일 경우 NULL 저장)
  PUT(NEXT_PTR(p), next);
  PUT(PREV_PTR(p), prev);

  if (next == NULL && prev == NULL)      // 연결할 노드 없음, 전역 포인터만 초기화
    listp = p; // 전역 포인터 listp 초기화

  else if (next != NULL && prev == NULL) // 첫 노드라면 다음 노드와 연결
    PUT(PREV_PTR(next), p), listp = p;
  
  else if (next == NULL && prev != NULL) // 마지막 노드라면 이전 노드와 연결
    PUT(NEXT_PTR(prev), p);
  
  else                                   // 중간 노드이면 양쪽과 연결
    PUT(PREV_PTR(next), p), PUT(NEXT_PTR(prev), p);
}

void list_remove(void *p) {
  void *prev = PREV_NODE(p), *next = NEXT_NODE(p);

  if (next != NULL && prev != NULL) // 가운데 노드일 경우 양쪽 노드와의 연결 삭제
    PUT(PREV_PTR(next), prev), PUT(NEXT_PTR(prev), next);
  
  else if (next != NULL && prev == NULL) // 첫 노드일 경우 다음 노드의 연결 삭제
    PUT(PREV_PTR(next), NULL), listp = next;

  else if (next == NULL && prev != NULL) // 마지막 노드일 경우 이전 노드의 연결 삭제
    PUT(NEXT_PTR(prev), NULL);

  else { // 유일한 노드일 경우 연결 해제할 노드 없음, 전역 포인터만 초기화
    listp = NULL;
  }
}

/** 
 * @brief 블록을 8bytes 단위로 정렬한 뒤 적절한 크기의 free block을 찾아 할당한다.
 */
void *mm_malloc(size_t size) {
  size_t extendsize;
  char *bp;

  // 크기가 0 이하인 할당은 무시
  if (size == 0)
    return NULL;

  // 8bytes 단위로 정렬, header/footer 크기 추가 (최소 할당 크기: 16bytes)
  if (size <= DSIZE)
    size = 2 * DSIZE;
  else
    size = ALIGN(size + DSIZE);

  bp = listp;
  while ((bp != NULL) && (size > GET_SIZE(HDRP(bp))))
    bp = NEXT_NODE(bp);

  // free block 탐색 후 할당, list에서는 삭제
  if (bp != NULL) {
    return place(bp, size);
  }

  // 적절한 크기의 free block이 없다면 메모리 확장 후 할당
  extendsize = MAX(size, CHUNKSIZE);
  if ((bp = extend_heap(extendsize)) == NULL) {
    return NULL;
  }

  return place(bp, size);
}

/**
 * @brief 블록의 메모리를 해제하고, free list에 삽입한 뒤 연결한다.        
 */
void mm_free(void* bp) {
  // 현재 블록의 크기를 받아 미할당 상태로 변환한다.
  size_t size = GET_SIZE(HDRP(bp));
  PUT(HDRP(bp), PACK(size, 0));
  PUT(FTRP(bp), PACK(size, 0));

  list_insert(bp, size);
  coalesce(bp);
}

/**
* @brief 블록을 제자리로, 또는 새로운 자리로 재할당한다.
*/
void* mm_realloc(void* ptr, size_t size) {
  void *newptr = ptr;
  size_t cur_size;
  int rsize, extendsize;

  // size == 0이면 mm_free(ptr)과 동일
  if (size == 0) {
    mm_free(ptr);
    return NULL;
  }

  // ptr == NULL이면 mm_malloc(size)와 동일
  if (ptr == NULL) {
    mm_malloc(size);
    return NULL;
  }

  // 1) 이전 블록 크기 정렬
  if (size <= DSIZE)
    size = 2 * DSIZE;
  else
    size = ALIGN(size + DSIZE);
  
  cur_size = GET_SIZE(HDRP(ptr));
  // 2) 재할당하는 블록 크기가 현재 블록 크기보다 크다면  
  if (cur_size < size) {
    size_t next_alloc = GET_ALLOC(HDRP(NEXT_BLKP(ptr)));
    size_t next_size = GET_SIZE(HDRP(NEXT_BLKP(ptr)));

    // 다음 블록이 free block/epilogue block이면, 블록을 합치고 난 뒤 부족한 만큼 추가로 확장
    if (!next_alloc || !next_size) {
      rsize = (int)cur_size + next_size - size;
      if (rsize < 0) {
        if (!next_size) { // 다음 블록이 epilogue block
          extendsize = MAX(-rsize, CHUNKSIZE);
          if (extend_heap(extendsize) == NULL)
            return NULL;
          rsize += extendsize;
        }
        else { // 다음 블록이 free block이면 확장 불가, 메모리 손상 위험 있으므로 일반적 재할당
          void* newptr = mm_malloc(size - DSIZE);
          memcpy(newptr, ptr, MIN(size, cur_size));
          mm_free(ptr);
          return newptr;
        }
      }
      
      // 다음 block을 free list에서 삭제한 뒤 현재 블록 재할당
      list_remove(NEXT_BLKP(ptr));
      PUT(HDRP(ptr), PACK(size + rsize, 1));
      PUT(FTRP(ptr), PACK(size + rsize, 1));
    }

    // 다음 블록이 할당된 블록이라면 새로운 위치에 payload 데이터 복사
    else {
      void* newptr = mm_malloc(size - DSIZE);
      memcpy(newptr, ptr, MIN(size, cur_size)); 
      mm_free(ptr);
      return newptr;
    }
  }

  // 재할당해야 할 블록이 현재 블록 크기보다 작다면, 갱신 X
  return newptr;
}

/**
 * @brief 입력된 free block을 삭제하고, 헤더/풋터를 적절히 초기화한다.
 * @note 할당하는 크기(≤96B)에 따라 분할 후 free block을 남기는 방향을 변경한다.
 */
static void *place(void *bp, size_t asize) {
  size_t size = GET_SIZE(HDRP(bp));
  size_t rsize = size - asize;

  list_remove(bp);
  
  // 더블워드 이하의 메모리를 할당할 경우, 그대로 할당한다.
  if (rsize <= DSIZE * 2) {
    PUT(HDRP(bp), PACK(size, 1));
    PUT(FTRP(bp), PACK(size, 1));
    return bp;
  }

  // 더블워드 이상 할당할 경우, 남은 메모리를 가용 블록 리스트에 추가한다.
  if (asize >= 96) {
    // 96byte 이상 큰 메모리를 할당할 경우, 가용 블록을 앞에 할당한다.
    PUT(HDRP(bp), PACK(rsize, 0));
    PUT(FTRP(bp), PACK(rsize, 0));
    PUT(HDRP(NEXT_BLKP(bp)), PACK(asize, 1));
    PUT(FTRP(NEXT_BLKP(bp)), PACK(asize, 1));
    list_insert(bp, rsize); 
    bp = NEXT_BLKP(bp);  // 할당되는 블록은 다음 블록이다.
  }
  else {
    // 96bytes 이하의 메모리를 할당할 경우, 가용 블록을 뒤에 할당한다.
    PUT(HDRP(bp), PACK(asize, 1));
    PUT(FTRP(bp), PACK(asize, 1));
    PUT(HDRP(NEXT_BLKP(bp)), PACK(rsize, 0));
    PUT(FTRP(NEXT_BLKP(bp)), PACK(rsize, 0));
    list_insert(NEXT_BLKP(bp), rsize);
  }

  return bp;
}

/**
 * @brief 앞 뒤 블록의 할당 여부에 따라 free block을 적절히 연결한다.
 */
static void *coalesce(void *bp) {
  size_t prev_alloc = GET_ALLOC(FTRP(PREV_BLKP(bp)));
  size_t next_alloc = GET_ALLOC(HDRP(NEXT_BLKP(bp)));
  size_t size = GET_SIZE(HDRP(bp));

  // 이전 블록, 다음 블록 할당 시 연결 X
  if (prev_alloc && next_alloc) {
    return bp;
  }

  // 다음 블록이 미할당 시 다음 블록과 연결
  // 다음 블록의 크기를 더해 현재 블록 헤더, 다음 블록 풋터에 저장
  else if (prev_alloc && !next_alloc) {
    list_remove(bp);
    list_remove(NEXT_BLKP(bp));
    size += GET_SIZE(HDRP(NEXT_BLKP(bp)));
    PUT(HDRP(bp), PACK(size, 0));
    PUT(FTRP(bp), PACK(size, 0));
  }

  // 이전 블록이 미할당 시 이전 블록과 연결
  // 이전 블록의 크기를 더해 이전 블록 헤더, 현재 블록 풋터에 저장
  else if (!prev_alloc && next_alloc) {
    list_remove(bp);
    list_remove(PREV_BLKP(bp));
    size += GET_SIZE(FTRP(PREV_BLKP(bp)));
    PUT(FTRP(bp), PACK(size, 0));
    PUT(HDRP(PREV_BLKP(bp)), PACK(size, 0));
    bp = PREV_BLKP(bp);
  }

  // 양쪽 모두 미할당 시 이전, 다음 블록과 연결
  // 이전, 다음 블록의 크기를 더해 이전 블록 헤더, 다음 블록 풋터에 저장
  else {
    list_remove(bp);
    list_remove(PREV_BLKP(bp));
    list_remove(NEXT_BLKP(bp));
    size += GET_SIZE(FTRP(PREV_BLKP(bp))) + GET_SIZE(HDRP(NEXT_BLKP(bp)));
    PUT(HDRP(PREV_BLKP(bp)), PACK(size, 0));
    PUT(FTRP(NEXT_BLKP(bp)), PACK(size, 0));
    bp = PREV_BLKP(bp);
  }

  list_insert(bp, size);
  return bp;
}