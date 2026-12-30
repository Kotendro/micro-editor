#include <stdio.h>
#include <unistd.h>
#include <termios.h>
#include <stdlib.h>
#include <string.h>

#define BACKSPACE "\x7f"
#define ENTER "\xD"
#define ARROW_UP "\x1b\x5b\x41"
#define ARROW_DOWN "\x1b\x5b\x42"
#define ARROW_RIGHT "\x1b\x5b\x43"
#define ARROW_LEFT "\x1b\x5b\x44"


#define _DynamicArray_insert(da, at, el, size) \
    do { \
        if (da->len >= da->capacity) { \
            if (da->capacity == 0) { \
                da->capacity = 8; \
            } else { \
                da->capacity *= 2; \
            } \
            da->items = realloc(da->items, sizeof(*da->items) * da->capacity); \
        } \
        memmove( \
            &da->items[at+1], \
            &da->items[at], \
            (da->len - at) * sizeof(*da->items) \
        ); \
        memcpy(&da->items[at], el, size); \
        da->len += 1; \
    } while(0)

#define _DynamicArray_cut(da, at) \
    do { \
        memmove( \
            &da->items[at], \
            &da->items[at+1], \
            (da->len - at-1) * sizeof(*da->items) \
        ); \
        da->len -= 1; \
    } while(0)

typedef struct {
    char* items;
    int len;
} Frame;

typedef struct {
    char (*items)[4];
    int len;
    int capacity;
} Row;

typedef struct {
    Row* items;
    int len;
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
    row->items = NULL;
    row->capacity = 0;
    row->len = 0;

    editor->rows.items = row;
    editor->rows.capacity = 1;
    editor->rows.len = 1;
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
        if (editor->cursor_y < rows->len-1) {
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
        Row row = {0};
        int insert_at = editor->cursor_y+1;
        _DynamicArray_insert(rows, insert_at, &row, sizeof(row));

        editor->cursor_y = insert_at;
        editor->cursor_x = 0;
    }
    /* Delete */
    else if (strncmp(BACKSPACE, input, input_size) == 0)
    {
        Row* row = &rows->items[editor->cursor_y];

        if (row->len <= 0 && rows->len > 1) /* Удаляем строку */
        {                
            int delete_at = editor->cursor_y;
            _DynamicArray_cut(rows, delete_at);
            
            if (editor->cursor_y > 0) editor->cursor_y -= 1;
            Row* row = &rows->items[editor->cursor_y];
            editor->cursor_x = row->len;
        } 
        else if (editor->cursor_x > 0) /* Смещаем символы в строке */
        {
            int delete_at = editor->cursor_x-1;
            _DynamicArray_cut(row, delete_at);

                Row* row = &rows->items[editor->cursor_y];
                editor->cursor_x = row->len;
            }
        } else if (editor->cursor_x > 0) {

            if (editor->cursor_x < row->len) {
                // Сместить все символы влево
                memmove(
                    &row->items[editor->cursor_x-1],
                    &row->items[editor->cursor_x],
                    (row->len - editor->cursor_x) * sizeof(*row->items)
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
        int insert_at = editor->cursor_x;
        _DynamicArray_insert(row, insert_at, input, input_size);

        editor->cursor_x += 1;
    }

    Frame frame;
    Frame_init(&frame);

    Frame_append(&frame, "\x1b[2J\x1b[0;0f", 11);
    for (int i=0; i<rows->len; i++) {
        Row* row = &rows->items[i];
        Frame_append(&frame, (char*)row->items, row->len * sizeof(*row->items));
        if (i+1<rows->len)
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

    write(STDOUT_FILENO, "\x1b[2J\x1b[0;0fSTARTED", 18);
    char buffer[4];
    while (1)
    {
        int sym_read = read(STDIN_FILENO, &buffer, sizeof buffer);
        cleanBuffer(buffer, sizeof buffer, sym_read);

        Editor_processInput(&editor, buffer, sizeof buffer);
    }
}
