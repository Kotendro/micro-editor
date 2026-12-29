#include <stdio.h>
#include <unistd.h>
#include <termios.h>
#include <stdlib.h>
#include <string.h>

#define BACKSPACE "\x7f"
#define ENTER "\xD"
#define ARROW_UP "\x1b\x5b\x41" // r [27|91|65|0] sym=3
#define ARROW_DOWN "\x1b\x5b\x42" // r [27|91|66|0] sym=3
#define ARROW_RIGHT "\x1b\x5b\x43" // r [27|91|67|0] sym=3
#define ARROW_LEFT "\x1b\x5b\x44" // r [27|91|68|0] sym=3

typedef struct {
    char* items;
    int len;
} Frame;

typedef struct {
    char (*symbols)[4];
    int len;
    int capacity;
} Row;

typedef struct {
    Row* items;
    int count;
    int capacity;
} Rows;

typedef struct {
    int cursor_x;
    int cursor_y;
    Rows rows;
} Editor;

typedef struct termios Termios;

void Termius_rawMode(Termios* t)
{
    tcgetattr(STDIN_FILENO, t);
    cfmakeraw(t);
    t->c_lflag |= ISIG; // чтобы принимать ctrl+C
    tcsetattr(STDIN_FILENO, TCSAFLUSH, t);
}

void Frame_init(Frame* frame)
{
    frame->items = NULL;
    frame->len = 0;
}
void Frame_free(Frame* frame)
{
    free(frame->items);
}

void Frame_append(Frame* frame, char* buffer, int buffer_size)
{
    frame->items = realloc(frame->items, sizeof(*frame->items) * (frame->len + buffer_size));
    
    memcpy(&frame->items[frame->len], buffer, buffer_size);
    frame->len += buffer_size;
}

void Editor_init(Editor* editor)
{
    editor->cursor_x = 0;
    editor->cursor_y = 0;

    Row* row = malloc(sizeof(Row));
    row->symbols = NULL;
    row->capacity = 0;
    row->len = 0;
    
    editor->rows.items = row;
    editor->rows.capacity = 1;
    editor->rows.count = 1;
}

void Editor_processInput(Editor* editor, char* input, int input_size)
{
    Rows* rows = &editor->rows;

    /* Arrow-Up */
    if (strncmp(ARROW_UP, input, input_size) == 0)
    {
        if (editor->cursor_y > 0) {
            editor->cursor_y -= 1;

            Row* row = &rows->items[editor->cursor_y];
            if (editor->cursor_x > row->len) {
                editor->cursor_x = row->len;
            }
        }
    }
    /* Arrow-Down */
    else if (strncmp(ARROW_DOWN, input, input_size) == 0)
    {
        if (editor->cursor_y < rows->count-1) {
            editor->cursor_y += 1;
            
            Row* row = &rows->items[editor->cursor_y];
            if (editor->cursor_x > row->len) {
                editor->cursor_x = row->len;
            }
        }
    }
    /* Arrow-Left */
    else if (strncmp(ARROW_LEFT, input, input_size) == 0)
    {
        if (editor->cursor_x > 0) {
            editor->cursor_x -= 1;
        }
    }
    /* Arrow-Right */
    else if (strncmp(ARROW_RIGHT, input, input_size) == 0)
    {
        Row* row = &rows->items[editor->cursor_y];

        if (editor->cursor_x <= row->len-1) {
            editor->cursor_x += 1;
        }
    }
    /* Enter */
    else if (strncmp(ENTER, input, input_size) == 0)
    {   
        if (rows->count >= rows->capacity) {
            if (rows->capacity == 0) {
                rows->capacity = 8;
            } else {
                rows->capacity *= 2;
            }
            rows->items = realloc(rows->items, sizeof(*rows->items) * rows->capacity);
        }

        int insert_at = editor->cursor_y+1;
        if (editor->cursor_y < rows->count-1) {
            // Смещаем все строки для вставки промежуточной
            memmove(
                &rows->items[insert_at+1],
                &rows->items[insert_at],
                (rows->count - insert_at) * sizeof(Row)
            );            
        } 
        Row* row = &rows->items[insert_at];
        row->symbols = NULL;
        row->len = 0;
        row->capacity = 0;
        
        rows->count += 1;
        editor->cursor_y = insert_at;
        editor->cursor_x = 0;
    }
    /* Delete */
    else if (strncmp(BACKSPACE, input, input_size) == 0)
    {
        Row* row = &rows->items[editor->cursor_y];
        
        if (row->len <= 0) {
            if (rows->count > 1) {
                // Смещаем все строки после удаления промежуточной
                if (editor->cursor_y < rows->count-1) {
                    int delete_at = editor->cursor_y;
                    memmove(
                        &rows->items[delete_at],
                        &rows->items[delete_at+1],
                        (rows->count - delete_at-1) * sizeof(Row)
                    );
                }
                rows->count -= 1;
                if (editor->cursor_y > 0) editor->cursor_y -= 1;                

                Row* row = &rows->items[editor->cursor_y];
                editor->cursor_x = row->len;
            }
        } else if (editor->cursor_x > 0) {
            
            if (editor->cursor_x < row->len) {
                // Сместить все символы влево
                memmove(
                    &row->symbols[editor->cursor_x-1],
                    &row->symbols[editor->cursor_x],
                    (row->len - editor->cursor_x) * sizeof(*row->symbols)
                );
            }
            
            row->len -= 1;
            editor->cursor_x -= 1;
        }
    }
    /* Default */
    else
    {    
        Row* row = &rows->items[editor->cursor_y];
        
        if (row->len >= row->capacity) {
            if (row->capacity == 0) {
                row->capacity = 8;
            } else {
                row->capacity *= 2;
            }
            row->symbols = realloc(row->symbols, sizeof(*row->symbols) * row->capacity);
        }
        
        if (editor->cursor_x < row->len) {
            // Сместить все символы вправо
            memmove(
                &row->symbols[editor->cursor_x+1],
                &row->symbols[editor->cursor_x],
                (row->len - editor->cursor_x) * sizeof(*row->symbols)
            );
        }
        memcpy(row->symbols[editor->cursor_x], input, input_size);
        row->len += 1;
        editor->cursor_x += 1;
        // printf("w [%d|%d|%d|%d]\n\r", row->symbols[row->count][0], row->symbols[row->count][1], row->symbols[row->count][2], row->symbols[row->count][3]);
    }

    Frame frame;
    Frame_init(&frame);

    Frame_append(&frame, "\x1b[2J\x1b[0;0f", 11);
    for (int i=0; i<rows->count; i++) {
        Row* row = &rows->items[i];
        Frame_append(&frame, (char*)row->symbols, row->len * sizeof(*row->symbols));
        if (i+1<rows->count)
            Frame_append(&frame, "\r\n", 2);
    }
    
    char buffer[32];
    int sym_read = snprintf(
        buffer, sizeof(buffer),
        "\x1b[%d;%df", editor->cursor_y+1, editor->cursor_x+1 
    );
    Frame_append(&frame, buffer, sym_read);
    
    write(STDOUT_FILENO, frame.items, frame.len);
    Frame_free(&frame);
}

/*
 * Заполняем buffer после end-индекса нулями
 */
void cleanBuffer(char* buffer, int buffer_size, int end)
{
    for (int i=end; i<buffer_size; i++)
        buffer[i]='\0';
}

int main()
{
    Editor editor;
    Editor_init(&editor);

    Termios termius;
    Termius_rawMode(&termius);

    write(STDOUT_FILENO, "\x1b[2J\x1b[0;0fSTARTED", 19);
    char buffer[4];
    while (1)
    {
        int sym_read = read(STDIN_FILENO, &buffer, sizeof buffer);
        cleanBuffer(buffer, sizeof buffer, sym_read);
        // printf("r [%d|%d|%d|%d] sym=%d\n\r", buffer[0], buffer[1], buffer[2], buffer[3], sym_read);

        Editor_processInput(&editor, buffer, sizeof buffer);
    }
}
