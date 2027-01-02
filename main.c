#include <assert.h>
#include <stdio.h>
#include <unistd.h>
#include <termios.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#define BACKSPACE "\x7f"
#define ENTER "\xD"
#define ARROW_UP "\x1b\x5b\x41"
#define ARROW_DOWN "\x1b\x5b\x42"
#define ARROW_RIGHT "\x1b\x5b\x43"
#define ARROW_LEFT "\x1b\x5b\x44"


#define _DynamicArray_insert(da_, at_, el_) \
    do { \
        if (da_->len >= da_->capacity) { \
            if (da_->capacity == 0) \
                da_->capacity = 8; \
            while (da_->len >= da_->capacity)\
                da_->capacity *= 2; \
            da_->items = realloc(da_->items, sizeof(*da_->items) * da_->capacity); \
        } \
        memmove( \
            &da_->items[at_+1], \
            &da_->items[at_], \
            (da_->len - at_) * sizeof(*da_->items) \
        ); \
        memcpy(&da_->items[at_], el_, sizeof(*da_->items)); \
        da_->len += 1; \
    } while(0)

/*
 * Объединяет два динамических массива в один.
 */
#define _DynamicArray_concat(da_dst_, da_src_, at_) \
    do { \
        int src_len_ = da_src_->len;\
        \
        if (da_dst_->len+src_len_ >= da_dst_->capacity) { \
            if (da_dst_->capacity == 0) \
                da_dst_->capacity = 8; \
            while (da_dst_->len+src_len_ > da_dst_->capacity) \
                da_dst_->capacity *= 2; \
            da_dst_->items = realloc(da_dst_->items, sizeof(*da_dst_->items) * da_dst_->capacity); \
        } \
        memmove( \
            &da_dst_->items[at_+src_len_], \
            &da_dst_->items[at_], \
            (da_dst_->len - at_) * sizeof(*da_dst_->items) \
        ); \
        for (int offset=0; offset<src_len_; offset++) \
            memcpy(&da_dst_->items[at_+offset], &da_src_->items[offset], sizeof(*da_dst_->items)); \
        da_dst_->len += src_len_; \
    } while(0)
    
#define _DynamicArray_delete(da_, at_, len_) \
    do { \
        if (len_ + at_ > da_->len) abort(); \
        memmove( \
            &da_->items[at_], \
            &da_->items[at_+len_], \
            (da_->len - at_-len_) * sizeof(*da_->items) \
        ); \
        da_->len -= len_; \
    } while(0)

/*
 * Сохраняет удаленную часть da_ в переменной out_ того же типа
 */
#define _DynamicArray_cut(da_, at_, len_, out_) \
    do { \
        if (len_ + at_ > da_->len) abort(); \
        \
        out_->items = realloc(out_->items, sizeof(*da_->items) * len_);\
        memcpy(&out_->items[0], &da_->items[at_], sizeof(*da_->items) * len_);\
        out_->capacity = len_;\
        out_->len = len_;\
        \
        memmove( \
            &da_->items[at_], \
            &da_->items[at_+len_], \
            (da_->len - at_-len_) * sizeof(*da_->items) \
        ); \
        da_->len -= len_; \
    } while(0)

#define _DynamicArray_free(da_) \
    do { \
        free(da_->items); \
        free(da_); \
    } while(0) \
    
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

#define X_TO_END INT_MAX /* Переместить курсор по X в конец строки */
void Editor_cursorSet(Editor* editor, int x, int y) {
    int rows_len = editor->rows.len;
    if (y > rows_len-1)
        y = rows_len-1;
    if (y >= 0)
        editor->cursor_y = y;

    int row_len = editor->rows.items[editor->cursor_y].len;
    if (x > row_len)
        x = row_len;
    if (x >= 0)
        editor->cursor_x = x;
}

void Editor_processInput(Editor* editor, char* input, int input_size)
{
    Rows* rows = &editor->rows;

    /* Arrow-Up */
    if (strncmp(ARROW_UP, input, input_size) == 0)
    {
        Editor_cursorSet(
            editor,
            editor->cursor_x,
            editor->cursor_y-1
        );
    }
    /* Arrow-Down */
    else if (strncmp(ARROW_DOWN, input, input_size) == 0)
    {
        Editor_cursorSet(
            editor,
            editor->cursor_x,
            editor->cursor_y+1
        );
    }
    /* Arrow-Left */
    else if (strncmp(ARROW_LEFT, input, input_size) == 0)
    {
        Editor_cursorSet(
            editor,
            editor->cursor_x-1,
            editor->cursor_y
        );
    }
    /* Arrow-Right */
    else if (strncmp(ARROW_RIGHT, input, input_size) == 0)
    {
        Editor_cursorSet(
            editor,
            editor->cursor_x+1,
            editor->cursor_y
        );
    }
    /* Enter */
    else if (strncmp(ENTER, input, input_size) == 0)
    {
        Row* row = &editor->rows.items[editor->cursor_y];
        int cut_at = editor->cursor_x;
        int len = row->len - cut_at;

        Row* cut = malloc(sizeof(Row));
        _DynamicArray_cut(row, cut_at, len, cut);

        int insert_at = editor->cursor_y+1;
        _DynamicArray_insert(rows, insert_at, cut);

        Editor_cursorSet(
            editor,
            0,
            insert_at
        );
    }
    /* Delete */
    else if (strncmp(BACKSPACE, input, input_size) == 0)
    {
        Row* row = &rows->items[editor->cursor_y];

        if (editor->cursor_x <= 0 && rows->len > 1) /* Удаляем строку */
        {
            int cut_len = row->len;
            Row* cut = malloc(sizeof(Row));
            _DynamicArray_cut(row, 0, cut_len, cut);
            _DynamicArray_delete(rows, editor->cursor_y, 1);

            int insert_at = editor->cursor_y-1;
            Row* insert_row = &rows->items[insert_at];
            int insert_row_before = insert_row->len;
            _DynamicArray_concat(insert_row, cut, insert_row->len);

            Editor_cursorSet(
                editor,
                insert_row_before,
                insert_at
            );
        }
        else if (editor->cursor_x > 0) /* Смещаем символы в строке */
        {
            int delete_at = editor->cursor_x-1;
            _DynamicArray_delete(row, delete_at, 1);

            Editor_cursorSet(
                editor,
                editor->cursor_x-1,
                editor->cursor_y
            );
        }
    }
    /* Default */
    else
    {
        Row* row = &rows->items[editor->cursor_y];
        int insert_at = editor->cursor_x;
        _DynamicArray_insert(row, insert_at, input);

        Editor_cursorSet(
            editor,
            editor->cursor_x+1,
            editor->cursor_y
        );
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
