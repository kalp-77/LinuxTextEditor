/*** include ***/

#define _DEFAULT_SOURCE
#define _BSD_SOURCE
#define _GNU_SOURCE

#include <stdio.h>
#include <unistd.h>
#include <termios.h>
#include <stdlib.h>
#include <ctype.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <string.h>
#include <stdarg.h>
#include <sys/types.h>
#include <time.h>
#include <fcntl.h>

/*** defines ***/
#define CTRL_KEY(k) ((k) & 0x1f)
#define ABUF_INIT {NULL, 0}
#define KILO_VERSION "1.0"
#define KILO_TABS_STOP 8
#define KILO_QUIT_TIMES 3

enum editorKey {  	
// using char value may lead to conflict replace it with int value large than char size
	//ARROW_LEFT = 'a';
	//ARROW_RIGHT = 'd';
	//ARROW_UP = 'w';
	//ARROW_DOWN = 's';
	
	BACKSPACE = 127,
	ARROW_LEFT = 1000,
	ARROW_RIGHT,
	ARROW_UP,
	ARROW_DOWN,
	PAGE_UP,
	PAGE_DOWN,
	HOME_KEY,
  	END_KEY,
  	DEL_KEY
};


/*** data ***/

// datatype to store rows of user text
typedef struct erow {  // erow - editor row
	int size;
	char *chars;  // pointer to dynamically allocated char data
	// rendering tabs
	int rsize;
	char *render;
} erow;
struct editorConfig {
	int cx, cy; // cursor position
	int screenrows;  // terminal screen rows
	int screencols;  // terminal screen cols
	int rowoff;      // pos of rows in file
	int coloff;	 // pos of col in file
	int numrows;     // number of rows
	
	// horizontal coordinate variable, E.rx. While E.cx is an index into the chars field of an erow, the E.rx variable will be an index into the render field. If there are no tabs on the current line, then E.rx will be the same as E.cx. If there are tabs, then E.rx will be greater than E.cx by however many extra spaces those tabs take up when rendered //
	int rx;
	erow *row; // pointer to store multiple lines
	char *filename;
	
	char statusmsg[80];
	time_t statusMsgTime;
	
	int dirty; // dirty flag indicates made changes but not saves in the file
	struct termios orig_termios; //Global variable, original terminal attributes 
};


struct editorConfig E; // editor state named E







/*** prototypes ***/ 
void editorSetStatusMessage(const char *fmt, ...);
void editorRefreshScreen();
char *editorPrompt(char *prompt);





/*** terminal ***/
void die(const char *s) {

	write(STDOUT_FILENO, "\x1b[2J", 4);	
	write(STDOUT_FILENO, "\x1b[H", 3);
	
	perror(s);
	exit(1);
}
// Disabling raw mode and retore terminals's original settings;
void disableRawMode() {

  	if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &E.orig_termios) == -1) die("tcsetattr");
}
// Modifying terminal behavior using termios API 
void enableRawMode() {
	
	if (tcgetattr(STDIN_FILENO, &E.orig_termios) == -1) die("tcgetattr");
	atexit(disableRawMode); // register our disableMode, calls automatically when the program exits by returning from main().
	
	struct termios raw = E.orig_termios; // get terminal attribute in raw variable
	
	// turning off canonical mode, read input byte by byte instead of line by line
		
		
	// Input flags - clear BRKINT, INPCK, ISTRIP, IXON, ICRNL
	raw.c_iflag &= ~(BRKINT | INPCK | ISTRIP | ICRNL | IXON); // IXON : Ctrl-S and Ctrl-Q turnOff
	
	// Control flags - set character size to 8 bits per byte
	raw.c_cflag |= (CS8);
  	
  	// Local flags - clear ECHO, ICANON
  	raw.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG);  // turning off ECHO, c_lflag field is for “local flags”

	// Output flags - clear OPOST
	raw.c_oflag &= ~(OPOST);
	tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
	
	// Control characters - read returns as soon as there is input
	// timeout animation
	raw.c_cc[VMIN] = 0;
  	raw.c_cc[VTIME] = 1;
  	
  	if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1) die("tcsetattr"); //writes the modified settings back to the terminal. 

}

/* waits for one keypress, and then returns it */
int editorReadKey() {
	int nread;
	char c;
	
	/* keep reading until exactly 1 byte is read
		read() - low level system call, 
		STDIN_FILENO - FileDescriptor(value=0)
		&c - keypress value stored in char c;
		1 - keep reading until exactly 1 byte
	*/
	while((nread = read(STDIN_FILENO, &c, 1)) != 1) {   
		if(nread == -1 && errno != EAGAIN) die("read");
	}

	if(c == '\x1b') {
		
		char seq[3];
		if(read(STDIN_FILENO, &seq[0], 1) != 1) return '\x1b';
		if(read(STDIN_FILENO, &seq[1], 1) != 1) return '\x1b';
		
		if(seq[0] == '[') {
			/* PAGE_UP : <esc>[5~  (extract 5)
			   PAGE_DOWN : <esc>[6~ (extract 6) 
			   HOME_KEY : <esc>[1~ or <esc>[7~ or <esc>H or <esc>OH
			   END_KEY : <esc>[4~ or <esc>[8~ or <esc>F or <esc>OF
			   DEL_KEY : <esc>[3~   
			*/
			if(seq[1] >= '0' && seq[1] <= '9') {
				if(read(STDIN_FILENO, &seq[2], 1) != 1) return '\x1b';
				if(seq[2] == '~') {
					switch (seq[1]) {
						case '1': return HOME_KEY;
						case '3': return DEL_KEY;
						case '4': return END_KEY;
						case '5': return PAGE_UP;
						case '6': return PAGE_DOWN;
						case '7': return HOME_KEY;
						case '8': return END_KEY;
					}
				}	
			}
			/* Arrow keys are in form of escape sequence:
				<esc>[A : arrow up
				<esc>[B : arrow down
				<esc>[C : arrow right
				<esc>[D : arrow left */
			else { 
				switch(seq[1]) {
					case 'A': return ARROW_UP;
					case 'B': return ARROW_DOWN;
					case 'C': return ARROW_RIGHT;
					case 'D': return ARROW_LEFT;
					case 'H': return HOME_KEY;
          				case 'F': return END_KEY;
				}
			}
		}
		else if (seq[0] == 'O') {
			switch (seq[1]) {
				case 'H': return HOME_KEY;
				case 'F': return END_KEY;
			}
		}
		
		return '\x1b';
	}
	else{
		return c;
	}
}

int getCursorPosition(int *rows, int *cols) { 
	char buf[32];
	unsigned int i = 0;
	
	// "\x1b[6n" - what is the current cursor positon 
	if(write(STDOUT_FILENO, "\x1b[6n", 4) != 4) return -1;
	
	while(i < sizeof(buf)-1) {
		if(read(STDIN_FILENO,&buf[i], 1) != 1) break;
		if(buf[i] == 'R') break;
		i++;
	}
	buf[i] = '\0';
	if(buf[0] != '\x1b' || buf[1] != '[') return -1; // make sure responds with esc char
	if(sscanf(&buf[2], "%d;%d", rows, cols)!=2) return -1;  //(24;80) parses this 
	return 0;
	
	/*
we don’t want to print '\x1b' character, the terminal would interpret it as an esc sequence and wouldn’t display it. we skip the first character in buf by passing &buf[1]. printf() expects strings to end we make sure to assign '\0' to final byte of buf.
response in buf in form of <esc>[24;80  (<esc>[row;col) 
	*/
}
/*
C- moves cursor to right end by value 999
B- moves cursor to bottom end by value 999
both commands stops the cursor moving out of terminal
*/
int getWindowSize(int *rows, int *cols) {
	struct winsize ws;
	
	if(ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == -1 || ws.ws_col == 0) {
		// if ioctl fails to get the window size alternate method :
		if(write(STDOUT_FILENO, "\x1b[999C\x1b[999B", 12) != 12) return -1;
		return getCursorPosition(rows, cols);
	}
	else {
		*cols = ws.ws_col;
		*rows = ws.ws_row;
		return 0;
	}	
}




/*** Row Operations ***/
int editorRowCxToRx(erow *row, int cx) {
	int rx = 0;
	for (int j = 0; j < cx; j++) {
		if (row->chars[j] == '\t') {
            		rx += (KILO_TABS_STOP - 1) - (rx % KILO_TABS_STOP);
        	}
        	rx++;
    	}
	return rx;
}

void editorUpdateRow(erow *row) {
	int tabs = 0;
	int j;
	for (j = 0; j < row->size; j++) if (row->chars[j] == '\t') tabs++;
	free(row->render);
	row->render = malloc(row->size + tabs*(KILO_TABS_STOP - 1) + 1);
	int idx = 0;
	for (j = 0; j < row->size; j++) {
		if (row->chars[j] == '\t') {
			row->render[idx++] = ' ';
			while (idx % KILO_TABS_STOP != 0) row->render[idx++] = ' ';
		} 
		else row->render[idx++] = row->chars[j];
	}
	row->render[idx] = '\0';
	row->rsize = idx;
}
void editorInsertRow(int at, char *s, size_t len) {

	if(at < 0 || at > E.numrows) return;
	E.row = realloc(E.row, sizeof(erow)*(E.numrows + 1));
	memmove(&E.row[at+1], &E.row[at], sizeof(erow)*(E.numrows - at));
	
	/* We have to tell realloc() how many bytes we want to allocate, 
	so we multiply the number of bytes each erow takes (sizeof(erow)) and multiply that by the number of rows we want. 
	Then we set at to the index of the new row we want to initialize, and replace each occurrence of E.row with E.row[at]. 
	Lastly, we change E.numrows = 1 to E.numrows++. */

	

	E.row[at].size = len;
	E.row[at].chars = malloc(len+1); 
	memcpy(E.row[at].chars, s, len); // copy string s to E.row.chars
	E.row[at].chars[len] = '\0';
	
	E.row[at].rsize = 0;
	E.row[at].render = NULL;
	editorUpdateRow(&E.row[at]);
	
	E.numrows++;
	E.dirty++;
}

void editorFreeRow(erow *row) {
	free(row->render);
	free(row->chars);
}
void editorDelRow(int at){
	if(at < 0 || at >= E.numrows) return;
	editorFreeRow(&E.row[at]);
	memmove(&E.row[at], &E.row[at+1], sizeof(erow)*(E.numrows - at -1));
	E.numrows--;
	E.dirty++;
}



void editorRowInsertChar(erow *row, int at, int c) {
	// at = index where we want to insert char
	if(at < 0 || at > row->size) at = row->size;
	row->chars = realloc(row->chars, row->size+2); // 2 because make room for '\0'
	memmove(&row->chars[at+1], &row->chars[at], row->size - at + 1); // same as memcpy, make room for new char
	row->size++;
	row->chars[at] = c; // assigning the char
	editorUpdateRow(row); // render and rsize gets updated to new row content
	E.dirty++;
}

void editorRowAppendString(erow *row, char *s, size_t len) {
	row->chars = realloc(row->chars,row->size + len + 1);
	memcpy(&row->chars[row->size], s, len);
	row->size += len;
	row->chars[row->size] = '\0';
	editorUpdateRow(row);
	E.dirty++;
}



/***  Editor operations ***/
// contains functions that we call from edtorProcessKeyPress()

void editorInsertChar(int c) {
	if(E.cy == E.numrows) editorInsertRow(E.numrows, "", 0); // cursor is on ~ after end of file, so we need to append a new row to the file before inserting a char there.
	editorRowInsertChar(&E.row[E.cy], E.cx, c); 
	E.cx++;  // after inserting the char we move cursor ahead
}


void editorRowDelChar(erow *row, int at) {
	if(at < 0 || at >= row->size) return;
	// memmove() to overwrite the deleted character with the characters that come after it
	memmove(&row->chars[at], &row->chars[at+1], row->size - at);
	row->size--;
	editorUpdateRow(row);
	E.dirty++;
}

void editorDelChar() {
	if(E.cy == E.numrows) return; //If the cursor’s past the end of the file, then there is nothing to delete
	
	if(E.cx == 0 && E.cy == 0) return;
	
	erow *row = &E.row[E.cy];
// if there is a character to the left of the cursor, we delete it and move the cursor one to the left
	if(E.cx > 0) {
		editorRowDelChar(row, E.cx-1);
		E.cx--;
	}
	else {
		E.cx = E.row[E.cy -1].size;
		editorRowAppendString(&E.row[E.cy-1],  row->chars, row->size);
		editorDelRow(E.cy);
		E.cy--;
	}
}

void editorInsertNewline() {
  if (E.cx == 0) {
    editorInsertRow(E.cy, "", 0);
  } else {
    erow *row = &E.row[E.cy];
    editorInsertRow(E.cy + 1, &row->chars[E.cx], row->size - E.cx);
    row = &E.row[E.cy];
    row->size = E.cx;
    row->chars[row->size] = '\0';
    editorUpdateRow(row);
  }
  E.cy++;
  E.cx = 0;
}







/*** file i/o ***/ 

// inserting to the disk
// 1. first convert array of erow struct to string that is read to be written out to file
// 2. add up length of each row of text, save totlen to buflen to create a string
// 3. after allocating the required memory, loop through rows and memcpy() the contents of each row to the end of the buffer, appending a newline char after each row.
// 4. return buf so that after saving contents the buf is freed;
void *editorRowsToString(int *buflen) {  // return pointer to buf
	int totlen = 0;
	int j;
	for(j=0; j<E.numrows; j++) totlen += E.row[j].size + 1;
	*buflen = totlen;
	
	char *buf = malloc(totlen);
	char *p = buf;
	for(j=0; j<E.numrows; j++) {
		memcpy(p, E.row[j].chars, E.row[j].size);
		p += E.row[j].size;
		*p = '\n';
		p++;
	}
	return buf;

}

void editorSave() {
	if(E.filename == NULL) {
		E.filename = editorPrompt("Save as: %s (ESC to cancel)");
		if (E.filename == NULL) {
			editorSetStatusMessage("Save aborted");
		      	return;
		}
	}
	int len;
	char *buf = editorRowsToString(&len);
	
	// O_CREAT : open() create newfile if doesn't exist;
	// O_RDWR : write to the existing file;
	// 0644 : since we used O_CREAT flg to create new file, 0644 standard permission gives the owner of file permission to read and write the file, and everyone else gets only read permission.
	// The return value (fd) is a file descriptor (an integer used to reference the file
	// ftruncate() sets the file’s size to the specified length.
	int fd = open(E.filename, O_RDWR | O_CREAT, 0644);
	if(fd != -1) {
		// proceed only if truncation is successfull
		if(ftruncate(fd, len) != -1) {
			// tries to write len bytes to the file
			if(write(fd, buf, len) == len) {
				close(fd);
				free(buf);
				E.dirty = 0;
				editorSetStatusMessage("%d bytes written to disk", len);
				return;
			}
		}
		close(fd);
	}
	free(buf);
	editorSetStatusMessage("Can't save! I/O error: %s", strerror(errno));
}

void editorOpen(char *filename) {  // reading and writing a file

	FILE *fp = fopen(filename, "r");
	E.filename = strdup(filename);  //makes a copy of the given string, allocating the required memory and assuming you will free() that memory.
	if(!fp) die("fopen");
	
	char *line = NULL;
	size_t linecap = 0;
	ssize_t linelen;
	while((linelen = getline(&line, &linecap, fp)) != -1) {
		while((linelen > 0) && (line[linelen-1] == '\n' || line[linelen-1] == '\r')) linelen--;
		
		editorInsertRow(E.numrows, line, linelen);
	}
	free(line);
	fclose(fp);
	E.dirty = 0;
	
}











/*** append buffer - (not efficient to syscall write() everytime) ***/
struct abuf {
	char *b;  //pointer to our buffer in memory
	int len;
};
// We want to replace all our write() calls with code that appends the string to a buffer, and then write() this buffer out at the end // 

void abAppend(struct abuf *ab, const char *s, int len) {
	char *new = realloc(ab->b, ab->len+len);  //reallocate memory (curr string size + size of string we are appending)
	if(new == NULL) return;
	memcpy(&new[ab->len], s, len);
	ab->b = new;
	ab->len += len;
}
void abFree(struct abuf *ab) {
	free(ab->b);
}









/*** output ***/
void editorScroll() {
	E.rx = 0;
	if (E.cy < E.numrows) E.rx = editorRowCxToRx(&E.row[E.cy], E.cx);
	if (E.cy < E.rowoff) E.rowoff = E.cy;
	if (E.cy >= E.rowoff + E.screenrows) E.rowoff = E.cy - E.screenrows + 1;
	if (E.rx < E.coloff) E.coloff = E.rx;
	if (E.rx >= E.coloff + E.screencols) E.coloff = E.rx - E.screencols + 1;
}


// drawing output to terminal
void editorDrawRows(struct abuf *ab) {
	int y;
	for(y = 0; y < E.screenrows; y++) {
		int filerow = y + E.rowoff;
		if(filerow >= E.numrows) {
			// welcome message
			if(E.numrows == 0 && y == E.screenrows / 3) {
				char welcome[80];
				int welcomelen = snprintf(welcome, sizeof(welcome), 
					"Kalp's editor --version %s", KILO_VERSION);
				if(welcomelen > E.screencols) welcomelen = E.screencols;
				int padding = (E.screencols-welcomelen)/2;
				if(padding) {
					abAppend(ab, "~", 1);
					padding--;
				}
				while(padding--) abAppend(ab, " ", 1); // space 1 byte
				abAppend(ab, welcome, welcomelen);
				
			}
			else {
			// write(STDOUT_FILENO, "~", 1); (not efficient to syscall everytime)
				abAppend(ab, "~", 1);
			}
		}
		else {
			int len = E.row[filerow].rsize - E.coloff;
			if(len < 0) len = 0;
			if(len > E.screencols) len = E.screencols;
			abAppend(ab, &E.row[filerow].render[E.coloff], len);
		}
	
		abAppend(ab, "\x1b[K", 3); // clear each line as we redraw them
		abAppend(ab, "\r\n", 2);
	}
}


void editorDrawStatusBar(struct abuf *ab) {
	abAppend(ab, "\x1b[7m", 4);
	char status[80], rstatus[80];
	int len = snprintf(status, sizeof(status),"%.20s - %d lines %s", 
		E.filename ? E.filename : "[No Name]", E.numrows, 
		E.dirty ? "(modified)": "");
	
	int rlen = snprintf(rstatus, sizeof(rstatus), "%d/%d", E.cy + 1, E.numrows);
	if(len > E.screencols) len = E.screencols;
	abAppend(ab,status,len);
	while(len<E.screencols) {
		if(E.screencols - len == rlen) {
			abAppend(ab, rstatus, rlen);
			break;
		}
		else { 
			abAppend(ab," ", 1);
			len++;
		}
	}
	abAppend(ab, "\x1b[m", 3);
}

void editorSetStatusMessage(const char *fmt, ...) { // ... meaning it can take any number of arguments.
	va_list ap; 
	va_start(ap, fmt);
	vsnprintf(E.statusmsg, sizeof(E.statusmsg), fmt, ap);//vsnprintf() helps us make our own printf()-style function
	va_end(ap);
	E.statusMsgTime = time(NULL);
}

void editorDrawerMessage(struct abuf *ab) {
	abAppend(ab, "\x1b[K", 3); //clear the message bar with the <esc>[K escape sequence
	int msglen = strlen(E.statusmsg);
	if(msglen > E.screencols) msglen = E.screencols;
	if(msglen && time(NULL) - E.statusMsgTime < 5) abAppend(ab, E.statusmsg, msglen); 

}

/*
ESC [ parameters command - ('[' = control sequence introducer) 
\x1b [ parameters 

"\x1b[2J" - ANSI escape code (tells terminal to clear entire screen
4 - number of bytes to write
1. \x1b - <ESC> (1byte or 27 in decimal)
2. [ - esc sequence to terminal starts with [ , instructs terminal to do various text formatting tasks
3. J -  command to clear the screen 
4. 2 - arguments [2-clear entire screen, 1-clear screen upto cursor, 0-clear screen from cursor to end of file 
*/
void editorRefreshScreen() {
	//write(STDOUT_FILENO, "\x1b[2J", 4);	
	//write(STDOUT_FILENO, "\x1b[H", 3); // H command to position cursor topleft
	
	editorScroll();
	 
	struct abuf ab = ABUF_INIT;
	
	abAppend(&ab, "\x1b[?25l", 6);  // hide cursor before refreshing l-setmode
	abAppend(&ab, "\x1b[H", 3);
	
	editorDrawRows(&ab);
	editorDrawStatusBar(&ab);
	editorDrawerMessage(&ab); 
	
	// positioning cursor
	char buf[32];
	snprintf(buf, sizeof(buf), "\x1b[%d;%dH", (E.cy-E.rowoff)+1, (E.rx-E.coloff)+1);
	abAppend(&ab, buf, strlen(buf));
	
	abAppend(&ab, "\x1b[?25h", 6);  // show cursor after refreshing h-resetmode
	
	write(STDOUT_FILENO, ab.b, ab.len);
	abFree(&ab);
}








/*** input - (deals with mapping keys to editor function at higher level) ***/  

char *editorPrompt(char *prompt) {
  size_t bufsize = 128;
  char *buf = malloc(bufsize);
  size_t buflen = 0;
  buf[0] = '\0';
  while (1) {
    editorSetStatusMessage(prompt, buf);
    editorRefreshScreen();
    int c = editorReadKey();
    if (c == DEL_KEY || c == CTRL_KEY('h') || c == BACKSPACE) {
      if (buflen != 0) buf[--buflen] = '\0';
    } else if (c == '\x1b') {
      editorSetStatusMessage("");
      free(buf);
      return NULL;
    } else if (c == '\r') {
      if (buflen != 0) {
        editorSetStatusMessage("");
        return buf;
      }
    } else if (!iscntrl(c) && c < 128) {
      if (buflen == bufsize - 1) {
        bufsize *= 2;
        buf = realloc(buf, bufsize);
      }
      buf[buflen++] = c;
      buf[buflen] = '\0';
    }
  }
}


//allow the user to move the cursor using the wasd keys
void editorMoveCursor(int key) {
	erow *row = (E.cy >= E.numrows) ? NULL : &E.row[E.cy];
    	switch (key) {
        	case ARROW_LEFT:
           		if (E.cx != 0) E.cx--;
            		else if (E.cy > 0) {
               			E.cy--;
               			E.cx = E.row[E.cy].size;
            		}
            		break;

        	case ARROW_RIGHT:
			if (row && E.cx < row->size) E.cx++;
			else if (row && E.cx == row->size) {
				E.cy++;
				E.cx = 0;
			}
			break;

        	case ARROW_UP:
            		if (E.cy != 0) E.cy--;
            		break;

        	case ARROW_DOWN:
            		if (E.cy < E.numrows) E.cy++;
            		break;
    	}

    	// Snap cursor to end of line if line is shorter
    	row = (E.cy >= E.numrows) ? NULL : &E.row[E.cy];
    	int rowlen = row ? row->size : 0;
    	if (E.cx > rowlen) {
        	E.cx = rowlen;
    	}
}



// waits for keypress, and then handles it, maps various ctrl+key variations */
void editorProcessKeyPress(int c) {

	static int quit_times = KILO_QUIT_TIMES;
	 switch (c) {
	 	case '\r':  // Enter key
	 		editorInsertNewline();
	 		break;
	 
	 	case CTRL_KEY('q'):
	 		if (E.dirty && quit_times > 0) {
				editorSetStatusMessage("WARNING!!! File has unsaved changes. "  "\nPress Ctrl-Q %d more times to quit.", quit_times);
				quit_times--;
 				return;
			} 
	 		write(STDOUT_FILENO, "\x1b[2J", 4);
	 		write(STDOUT_FILENO, "\x1b[H", 3);
	 		exit(0);
	 			 
	 	case CTRL_KEY('s'): 
	 		editorSave();
	 		break;		
	 	case HOME_KEY: 
	 		E.cx = 0;
	 		break;
	 	case END_KEY:
	 		E.cx = E.screencols-1;
	 		break;
	 	case PAGE_UP:
	 	case PAGE_DOWN:
	 		{ 
	 			int times = E.screenrows;
	 			while(times--) editorMoveCursor(c == PAGE_UP ? ARROW_UP : ARROW_DOWN);
	 		}
	 		break;
	 	case ARROW_UP:
    		case ARROW_DOWN:
    		case ARROW_LEFT:
    		case ARROW_RIGHT:
			editorMoveCursor(c);
			break;
			
			
		// handling special character key press
		case BACKSPACE:
		case CTRL_KEY('h'):   // sends control code 8, same as backspace char sends
		case DEL_KEY:
			if (c == DEL_KEY) editorMoveCursor(ARROW_RIGHT);
      editorDelChar();
			break;
			
			
		case CTRL_KEY('l'):  // Escape, don't do anything when pressed
		case '\x1b':    // ignore the other escape key character, not required
			break;
			
		default:
			editorInsertChar(c);
			break;
	 }
	quit_times = KILO_QUIT_TIMES;	
}




/*** init ***/
void initEditor() {
	E.cx = 0;
	E.cy = 0;
	E.rowoff = 0;
	E.coloff = 0;
	E.rx = 0;
	E.numrows = 0; // curr row doesnt contains data
	E.row = NULL;
	E.filename = NULL;
	E.statusmsg[0] = '\0';
	E.statusMsgTime = 0;
	if(getWindowSize(&E.screenrows, &E.screencols) == -1) die("getWindowSize");
	E.screenrows -= 2;
	E.dirty = 0;
}




int main(int argc, char *argv[]) {
	enableRawMode();  // Disabling ECHO (like password, what you type will not be visible) // reading character by character
	initEditor();
	
	if(argc >= 2) {
		editorOpen(argv[1]);
	}
	
	editorSetStatusMessage("HELP: Ctrl-S = save | Ctrl-Q = quit");
	while (1) {
		editorRefreshScreen();
		int c = editorReadKey();
		editorProcessKeyPress(c);
	}

	return 0;
}















