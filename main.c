#include <stdio.h>
#include <unistd.h>
#include <termios.h>
#include <stdlib.h>
#include <string.h>

#define BACKSPACE "\x7f"
#define ENTER "\xD"



typedef struct {
    char (*items)[4];
    int count;
    int capacity;
} Row;

typedef struct {
    int cursor_x;
    int cursor_y;
    Row row;
} Editor;

typedef struct termios Termios;


void Termius_rawMode(Termios* t)
{
    tcgetattr(STDIN_FILENO, t);
    cfmakeraw(t);
    t->c_lflag |= ISIG; // чтобы принимать ctrl+C
    tcsetattr(STDIN_FILENO, TCSAFLUSH, t);
}

void Editor_init(Editor* e)
{
    e->cursor_x = 0;
    e->cursor_y = 0;

    e->row.items = NULL;
    e->row.capacity = 0;
    e->row.count = 0;
}


void Editor_processInput(Editor* editor, char* buffer, int buffer_size)
{
    Row* row = &editor->row;

    // ENTER
    if (strncmp(ENTER, buffer, buffer_size) == 0)
    {
        ;
    }
    // BACKSPACE
    else if (strncmp(BACKSPACE, buffer, buffer_size) == 0)
    {
        if (row->count <= 0)
            return;
        row->count -= 1;    
    }
    // DEFAULT
    else
    {
        if (row->count >= row->capacity) {
            if (row->capacity == 0) {
                row->capacity = 8;
            } else {
                row->capacity *= 2;
            }
            row->items = realloc(row->items, sizeof(*row->items) * row->capacity);
        }
        memcpy(row->items[row->count], buffer, buffer_size);
        printf("w [%d|%d|%d|%d]\n\r", row->items[row->count][0], row->items[row->count][1], row->items[row->count][2], row->items[row->count][3]);
        row->count += 1;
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
        printf("r [%d|%d|%d|%d] sym=%d\n\r", buffer[0], buffer[1], buffer[2], buffer[3], sym_read);


        Editor_processInput(&editor, buffer, sizeof buffer);

        write(STDOUT_FILENO, "\x1b[2K\r", 5);
        write(STDOUT_FILENO, editor.row.items, editor.row.count*(sizeof buffer));
    }
}
