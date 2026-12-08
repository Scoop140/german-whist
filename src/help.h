/* help.h - DOS-style paged document viewer used by the rules reference
   and the history essay.

   Text markup, at the start of a line:
     #  heading (yellow)        !  emphasis (bright red)
     %  card illustration: tokens such as AS 10H QC, XX = face down, -- = gap
     ~  small dim note           (other lines are plain text, 76 columns)
*/
#ifndef GW_HELP_H
#define GW_HELP_H

#include "app.h"

typedef struct {
    const char *title;
    const char *text;
} DocSection;

#define MAX_DOC_PAGES 96

typedef struct {
    const char *doc_title;
    const DocSection *sections;
    int nsec;
    int page;                       /* 0 = contents */
    int npages;
    int page_sec[MAX_DOC_PAGES];
    int page_line[MAX_DOC_PAGES];   /* first line index within the section */
    int sec_first_page[40];
} Pager;

void pager_init(Pager *p, const char *title, const DocSection *secs, int nsec);
void pager_goto_section(Pager *p, int sec);
int  pager_event(Pager *p, const InputEvent *ev);   /* returns 1 if user asked to return */
void pager_draw(Pager *p, App *app);

#endif
