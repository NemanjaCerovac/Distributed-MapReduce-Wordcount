#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <pthread.h>
#include <zmq.h>

#define MAX_LENGTH 1500

// Function that checks if character is a letter
int valid_char(unsigned char c){
    return (c >= 'a' && c <= 'z')|| (c>= 'A' && c <= 'Z');
}
// Function that checks if character is a digit
int valid_digit(unsigned char c){
    return (c >= '0' && c <= '9');
}
// function converts capital to small letters
unsigned char to_small_letters(unsigned char c){
    if (c >= 'A' && c <= 'Z')
    {
        c = (unsigned char)(c - 'A' + 'a');
    }
    return c;
}
//reads in chunks (1496)
//saves chunk with strdup 
char **read_chunks(FILE *fp, size_t *out_n)
{
    char **chunks = NULL;
    size_t n = 0, cap = 0;

    char tail[1497];
    size_t tail_len = 0;
    tail[0] = '\0';

    while (1)
    {
        char buf[1497];
        size_t to_read = 1496 - tail_len;

        if (tail_len > 0)
        {
            memcpy(buf, tail, tail_len);
        }

        size_t got = fread(buf + tail_len, 1, to_read, fp);
        if (got == 0 && tail_len == 0)
        {
            break; 
        }

        size_t len = tail_len + got;
        buf[len] = '\0';
        tail_len = 0;
        tail[0] = '\0';
        //find last word going backwards in chunk
        if (len > 0 && valid_char((unsigned char)buf[len - 1]))
        {
            size_t j = len;
            while (j > 0 && valid_char((unsigned char)buf[j - 1]))
            {
                j--;
            }
            tail_len = len - j;
            //put rest in next chunk
            if (tail_len > 0)
            {
                memcpy(tail, buf + j, tail_len);
                tail[tail_len] = '\0';
                buf[j] = '\0';
                len = j;
            }
        }
        //safety
        if (len == 0)
        {
            continue;
        }
        if (n == cap)
        {
            if (cap == 0)
            {
                cap = 64;
            }
            else
            {
                cap = cap * 2;
            }
            char **tmp = realloc(chunks, cap * sizeof(*chunks));
            if (!tmp)
            {
                perror("realloc"); 
                exit(EXIT_FAILURE);
            }
            chunks = tmp;
        }
        chunks[n] = strdup(buf);
        if (!chunks[n]) 
        {
            perror("strdup"); 
            exit(EXIT_FAILURE);
        }
        n++;
    }
    if (tail_len > 0)
    {
        if (n == cap)
        {
            if (cap == 0)
            {
                cap = 64;
            }
            else
            {
                cap = cap * 2;
            }
            char **tmp = realloc(chunks, cap * sizeof(*chunks));
            if (!tmp)
            {
                perror("realloc"); 
                exit(EXIT_FAILURE);
            }
            chunks = tmp;
        }
        chunks[n] = strdup(tail);
        if (!chunks[n])
        {
            perror("strdup"); 
            exit(EXIT_FAILURE);
        }
        n++;
    }

    *out_n = n;
    return chunks;
}
//struct for arguments for chunks
typedef struct worker_args
{
    void *zmq_context;
    int port;
    char payload[MAX_LENGTH+1];
    char response[MAX_LENGTH+1];
} worker_args;

//everything for hashmap 

//each slot struct
typedef struct
{
    char *key;
    int count;
    int used;
} hash_slot;
//map struct
typedef struct
{
    hash_slot *slots;
    int cap;
    int size;
} hashmap;
//word to hash number (djb2)
unsigned long hash_str(const char *s)
{
    unsigned long h = 5381;
    unsigned char c;
    while ((c = (unsigned char)*s++) != 0)
    {
        h = h * 33 + c;
    }
    return h;
}
//starts empty hashmap
void hashmap_init(hashmap * hm, int cap)
{
    hm->cap = cap;
    hm->size = 0;
    hm->slots = calloc(cap, sizeof(hash_slot));
    if (!hm->slots)
    {
        perror("calloc");
        exit(EXIT_FAILURE);
    }
}
//frees all keys and array
void hashmap_free(hashmap *hm)
{
    if (!hm || !hm -> slots)
    {
        return;
    }
    for (int i = 0; i < hm->cap; i++)
    {
        if (hm->slots[i].used)
        {
            free(hm->slots[i].key);
        }
    }
    free(hm->slots);
    hm->slots = NULL;
    hm->cap = 0;
    hm->size = 0;
}
//if word in  hashmap increase count by add, else new count
void hashmap_add(hashmap *hm, const char *key, int add)
{
    if (hm->cap == 0)
    {
        hashmap_init(hm, 1024);
    }
    //builds new hashmap if map full
    if (hm->size * 10 >= hm->cap * 9)
    {
        hashmap nhm;
        hashmap_init(&nhm, hm->cap * 2 + 1);
        for (int j = 0; j < hm->cap; j++)
        {
            if (!hm->slots[j].used)
            {
                continue;
            }
            const char *old_key = hm->slots[j].key;
            int old_val = hm->slots[j].count;
            unsigned long h2 = hash_str(old_key);
            size_t k = (size_t)(h2 % (unsigned long)nhm.cap);
            while (nhm.slots[k].used)
            {
                k = (k +1) % (size_t)nhm.cap;
            }
            nhm.slots[k].used = 1;
            nhm.slots[k].key = strdup(old_key);
            if (!nhm.slots[k].key)
            {
                perror("strdup");
                exit(EXIT_FAILURE);
            }
            nhm.slots[k].count = old_val;
            nhm.size++;
        }
        hashmap_free(hm);
        *hm = nhm;
    }
    //
    unsigned long h = hash_str(key);
    size_t i = (size_t)(h % (unsigned long)hm->cap);
    while(1)
    {
        //+ add
        if (!hm->slots[i].used)
        {
            hm->slots[i].used = 1;
            hm->slots[i].key = strdup(key);
            if (!hm->slots[i].key)
            {
                perror("strdup");
                exit(EXIT_FAILURE);
            }
            hm->slots[i].count = add;
            hm->size++;
            return;
        }
        // new count
        if (strcmp(hm->slots[i].key, key) == 0)
        {
            hm->slots[i].count += add;
            return;
        }
        i = (i + 1) % (size_t)hm->cap;
    }
}
//reads word(makes it small) and number from string and calls hashmap_add
void parse_reduce_add(hashmap *hm, char *s)
{
    int i = 0;
    while (s[i] != '\0')
    {
        if (!valid_char((unsigned char)s[i]))
        {
            i++;
            continue;
        }
        char word[128];
        int w = 0;
        while (valid_char((unsigned char)s[i]))
        {
            if ((size_t)w + 1 < sizeof(word))
            {
                unsigned char c = (unsigned char)s[i];
                word[w++] = (char)to_small_letters(c);
            }
            i++;
        }
        word[w] = '\0';
        int count = 0;
        int has_digit = 0;
        while (valid_digit((unsigned char)s[i]))
        {
            has_digit = 1;
            count = count * 10 + (s[i] - '0');
            i++;
        }
        if (word[0] != '\0'&& has_digit)
        {
            hashmap_add(hm, word, count);
        }
    }
}
//struct for output per word
typedef struct
{
    char *word;
    int count;
} result_output;

//comp for qsort, first frequency then alphabetically
int comp(const void *a, const void *b)
{
    result_output *x = (result_output*)a;
    result_output *y = (result_output*)b;
    if (x->count != y->count)
    {
        return (y->count - x->count);
    }
    return strcmp(x->word, y->word);
}

//send and recv from worker
void *worker_req(void *arg){

    worker_args *a = arg;
    void *socket = zmq_socket(a->zmq_context, ZMQ_REQ);
    //make endpoint, connect
    char endpoint[64];
    sprintf(endpoint, "tcp://localhost:%d", a->port);
    zmq_connect(socket, endpoint);
    //send payload
    zmq_send(socket, a->payload, strlen(a->payload) + 1, 0);
    //save response
    int x = zmq_recv(socket, a->response, MAX_LENGTH, 0);
    if(x >= 0)
    {
        a->response[x] = '\0';
    }
    else
    {
        a->response[0] = '\0';
    }
    zmq_close(socket);
    return NULL;
}

int main(int argc, char *argv[]){
    if (argc < 3) 
    {
        fprintf(stderr, "Wrong number of arguments\n");
		exit(EXIT_FAILURE); //1
	}

    int n_workers = argc - 2;
    //2.8.2. genau ein zmq context
    void *context = zmq_ctx_new();

    FILE *fp = fopen(argv[1], "r");
    if(!fp)
    {
        perror("Failed to open FILE");
        exit(EXIT_FAILURE);
    }
    //cut in chunks
    size_t chunk_num = 0;
    char **chunks = read_chunks(fp, &chunk_num);
    fclose(fp);

    // map threaded in batches of n_workers
    worker_args *args = calloc(chunk_num, sizeof(*args));

    pthread_t *threads = calloc((size_t)n_workers, sizeof(*threads));
    if (!threads)
    {
        perror("calloc"); exit(EXIT_FAILURE);
    }

    for (size_t base = 0; base < chunk_num; base += (size_t)n_workers)
    {
        size_t batch = chunk_num - base;
        if (batch > (size_t)n_workers)
        {
            batch = (size_t)n_workers;
        }
        for (size_t j = 0; j < batch; j++)
        {
            size_t i = base + j;

            args[i].zmq_context = context;
            args[i].port = atoi(argv[2 + (i % (size_t)n_workers)]);
            snprintf(args[i].payload, sizeof(args[i].payload),
                    "map%.*s", 1496, chunks[i]);

            int rc = pthread_create(&threads[j], NULL, worker_req, &args[i]);
            if (rc != 0)
            {
                worker_req(&args[i]);
                threads[j] = (pthread_t)0;
            }
        }
        //wait for responses
        for (size_t j = 0; j < batch; j++)
        {
            if (threads[j])
            {
                pthread_join(threads[j], NULL);
            }
        }
    }
    //free chunks and threads
    free(threads);
    for (size_t i = 0; i < chunk_num; i++)
    {
        free(chunks[i]);
    }
    free(chunks);

    //reducing
    hashmap hm;
    hashmap_init(&hm, 5000);
    for (size_t i = 0; i < chunk_num; i++)
    {
        worker_args red;
        memset(&red, 0, sizeof(red));
        red.zmq_context = context;
        red.port = atoi(argv[2 + (int)(i%(size_t)n_workers)]);
        snprintf(red.payload, sizeof(red.payload), "red%.*s", 1496, args[i].response);
        worker_req(&red);
        parse_reduce_add(&hm, red.response);
    }
    //build output array
    result_output *arr = malloc(hm.size * sizeof(*arr));
    if (!arr)
    {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    int k = 0;
    for (int i= 0; i < hm.cap; i++)
    {
        if (hm.slots[i].used)
        {
            arr[k].word = hm.slots[i].key;
            arr[k].count = hm.slots[i].count;
            k++;
        }
    }
    //sort 
    qsort(arr, k, sizeof(*arr), comp);
    //print formated output
    printf("word,frequency\n");
    for (int i = 0; i < k; i++)
    {
        printf("%s,%d\n", arr[i].word, arr[i].count);
    }
    //send rip to close workers
    for(size_t i=0; i < (size_t)n_workers; i++){
        worker_args rip;
        memset(&rip, 0, sizeof(rip));
        rip.zmq_context = context;
        rip.port = atoi(argv[2 + i]);
        strcpy(rip.payload, "rip");
        worker_req(&rip);
    }
    //free rest
    free(arr);
    hashmap_free(&hm);
    free(args);
    zmq_ctx_term(context);
    return 0;
}