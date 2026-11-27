#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <zmq.h>

#define MAX_LENGTH 1500 // Chunk max size
#define TYPE_LENGTH 3 // Type is map, red, rip
#define MAX_WORD_LENGTH 64

// Function that checks if character is a letter
int valid_char(unsigned char c){
    return (c >= 'a' && c <= 'z')|| (c>= 'A' && c <= 'Z');
}
// function converts capital to small letters
unsigned char to_small_letters(unsigned char c){
    if (c >= 'A' && c <= 'Z')
    {
        c = (unsigned char)(c - 'A' + 'a');
    }
    return c;
}
//word and count struct
typedef struct{
    char word[MAX_WORD_LENGTH];
    int count;
} word_and_count;
// Function receives payload and saves mapped output in response
void map(char *payload, char *response){
    int i = 0;
    word_and_count words[5000];
    int word_count = 0;
    while (payload[i] != '\0')
    {
        //skip until letter
        while (payload[i] != '\0' && !valid_char(payload[i]))
        {
            i++;
        }
        //if finished
       if (payload[i] == '\0')
        {
            break;
        }

        int word_len = 0;
        char curr_word[MAX_WORD_LENGTH];
        //read letters
        while (payload[i] != '\0' && valid_char(payload[i]))
        {
           if (word_len < MAX_WORD_LENGTH - 1)
           {
                unsigned char c = (unsigned char)payload[i];
                c = (unsigned char)to_small_letters(c);
                curr_word[word_len++] = (char)c;
           }
           i++;

        }
        curr_word[word_len] = '\0';
        //check if word already in words[]
         int word_pos = -1;
        for (int j = 0; j < word_count; j++)
        {
            if (strcmp(words[j].word, curr_word) == 0)
            {
                word_pos = j;
                break;
            }
        }
        //if yes, then count++
        if (word_pos != -1)
        {
            words[word_pos].count++;
        }
        //if no, new word
        else if (word_count < (int)(sizeof(words) / sizeof(words[0])))
        {
            strncpy(words[word_count].word, curr_word, MAX_WORD_LENGTH - 1);
            words[word_count].word[MAX_WORD_LENGTH - 1] = '\0';
            words[word_count].count = 1;
            word_count++;
        }
    }
    //build response
    response[0] = '\0';
    int pos = 0;
    for (int j = 0; j < word_count; j++)
    {
        int word_len = strlen(words[j].word);
        int cnt = words[j].count;
        if (pos + word_len + cnt + 1 > 1496)
        {
            continue;
        }
        //copy word
        memcpy(response + pos, words[j].word, word_len);
        pos += word_len;
        //cnt 1s
        for (int k = 0; k < cnt; k++)
        {
            response[pos++] = '1';
        }
        response[pos] = '\0';
    }
}

// Function receives payload and saves reduced output in response
//big part basically same as map
void red(char *payload, char *response){
    int i = 0;
    word_and_count words[5000];
    int word_count = 0;
    while (payload[i] != '\0')
    {
        //skip until letter
        while (payload[i] != '\0' && !valid_char(payload[i]))
        {
            i++;
        }
        //if finished 
       if (payload[i] == '\0')
        {
            break;
        }
        int word_len = 0;
        char curr_word[MAX_WORD_LENGTH];
        //read letters
        while (payload[i] != '\0' && valid_char(payload[i]))
        {
            if (word_len < MAX_WORD_LENGTH - 1)
            {
                unsigned char c = (unsigned char)payload[i];
                c = (unsigned char)to_small_letters(c);
                curr_word[word_len++] = (char)c;
            }
            i++;
        }
        curr_word[word_len] = '\0';
        //count 1s
        int cnt = 0;
        while (payload[i] == '1')
        {
            cnt++;
            i++;
        }
        //check if in words[]
        int word_pos = -1;
        for (int j = 0; j < word_count; j++)
        {
            if (strcmp(words[j].word, curr_word) == 0)
            {
                word_pos = j;
                break;
            }
        }
        //if yes, then 
        if (word_pos != -1)
        {
            words[word_pos].count += cnt;
        }
        //else new word
        else if (word_count < 5000)
        {
            strncpy(words[word_count].word, curr_word, MAX_WORD_LENGTH - 1);
            words[word_count].word[MAX_WORD_LENGTH - 1] = '\0';
            words[word_count].count = cnt;
            word_count++;
        }
    }
    //build response
    response[0] = '\0';
    int pos = 0;
    for (int j = 0; j < word_count; j++)
    {
        char num[32];
        snprintf(num, sizeof(num), "%d", words[j].count);
        int word_len = strlen(words[j].word);
        int num_len = strlen(num);
        if (pos + word_len + num_len + 1 > 1496)
        {
            continue;
        }
        //write word
        memcpy(response + pos, words[j].word, word_len);
        pos += word_len;
        //write number
        memcpy(response + pos, num, num_len);
        pos += num_len;
        response[pos] = '\0';
    }
}

int main(int argc, char *argv[]){
    if(argc < 2){
        fprintf(stderr, "Wrong number of arguments\n");
		exit(EXIT_FAILURE); //1
    }

    void *context = zmq_ctx_new();
    void *socket = zmq_socket(context, ZMQ_REP);

    for(int i = 1; i < argc; i++){
        char endpoint[256];
        sprintf(endpoint, "tcp://*:%s", argv[i]);
        int rc = zmq_bind(socket, endpoint);
        assert(rc == 0);
    }


    while(1){
        char buf[MAX_LENGTH] = {0};
        int nbytes = zmq_recv(socket,buf, MAX_LENGTH-1, 0);
        assert(nbytes != -1);
        buf[nbytes] = '\0';
        //map/red/rip + payload
        char type[TYPE_LENGTH + 1] = {0};
        strncpy(type, buf, TYPE_LENGTH);
        char *payload = buf + TYPE_LENGTH;
        
        char response[MAX_LENGTH] = {0};

        if(strcmp(type, "map") == 0){
            map(payload, response);
            zmq_send(socket, response, strlen(response) + 1, 0);
        }else if(strcmp(type, "red") == 0){
            red(payload, response);
            zmq_send(socket, response, strlen(response) + 1, 0);
        }else if(strcmp(type, "rip") == 0){
            zmq_send(socket, "rip\0", 4, 0);
            break;
        }else{
            exit(EXIT_FAILURE);
        }
    }
    
    zmq_close(socket);
    zmq_ctx_term(context);
    return 0;
}