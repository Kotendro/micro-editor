#include <stdio.h>
#include <unistd.h>
#include <termios.h>
#include <stdlib.h>
#include <string.h>

#define BACKSPACE "\x7f"
#define ENTER "\xD"


typedef struct {
    char (*symbols)[4];
    int count;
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

void Editor_init(Editor* editor)
{
    editor->cursor_x = 0;
    editor->cursor_y = 0;

    Row* row = malloc(sizeof(Row));
    row->symbols = NULL;
    row->capacity = 0;
    row->count = 0;
    
    editor->rows.items = row;
    editor->rows.capacity = 1;
    editor->rows.count = 1;
}

void Editor_processInput(Editor* editor, char* buffer, int buffer_size)
{
    Rows* rows = &editor->rows;

    /* Enter */
    if (strncmp(ENTER, buffer, buffer_size) == 0)
    {   
        if (rows->count >= rows->capacity) {
            if (rows->capacity == 0) {
                rows->capacity = 8;
            } else {
                rows->capacity *= 2;
            }
            rows->items = realloc(rows->items, sizeof(*rows->items) * rows->capacity);
        }
        rows->count += 1;
        editor->cursor_y += 1;

        Row* row = &rows->items[editor->cursor_y];
        row->count = 0;
        row->capacity = 0;
    }
    /* Delete */
    else if (strncmp(BACKSPACE, buffer, buffer_size) == 0)
    {
        Row* row = &rows->items[editor->cursor_y];
        
        if (row->count <= 0) {
            if (rows->count > 1) {
                // TODO?: data erase
                rows->count -= 1;
                editor->cursor_y -= 1;
            }
        } else {
            // TODO?: data erase
            row->count -= 1;
        }
    }
    /* Default */
    else
    {    
        Row* row = &rows->items[editor->cursor_y];
        
        if (row->count >= row->capacity) {
            if (row->capacity == 0) {
                row->capacity = 8;
            } else {
                row->capacity *= 2;
            }
            row->symbols = realloc(row->symbols, sizeof(*row->symbols) * row->capacity);
        }
        memcpy(row->symbols[row->count], buffer, buffer_size);
        row->count += 1;
        // printf("w [%d|%d|%d|%d]\n\r", row->symbols[row->count][0], row->symbols[row->count][1], row->symbols[row->count][2], row->symbols[row->count][3]);
    }

    write(STDOUT_FILENO, "\x1b[2J\r", 5);
    for (int i=0; i<rows->count; i++) {
        Row* row = &rows->items[i];        
        write(STDOUT_FILENO, row->symbols, row->count*buffer_size);
        if (i+1<rows->count)
            write(STDOUT_FILENO, "\n\r", 2);
    }
    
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


    printf("start\n\r");
    char buffer[4];
    while (1)
    {
        int sym_read = read(STDIN_FILENO, &buffer, sizeof buffer);
        cleanBuffer(buffer, sizeof buffer, sym_read);
        // printf("r [%d|%d|%d|%d] sym=%d\n\r", buffer[0], buffer[1], buffer[2], buffer[3], sym_read);

        Editor_processInput(&editor, buffer, sizeof buffer);
    }
}
