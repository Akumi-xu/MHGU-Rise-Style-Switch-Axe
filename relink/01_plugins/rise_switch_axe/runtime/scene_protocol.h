#pragma once
/* ARM -> native snapshot. No retained guest pointers and no writable game data. */
enum { SAX_RESET, SAX_DRAW };
enum { SAX_ACCEPTED=1, SAX_DRAWN_WIRE=2 };
enum { SAX_KEY, SAX_BURST, SAX_WYVERN, SAX_FOLLOW, SAX_COUNTER, SAX_SLASH };
enum { STRAND_NONE, GAMBIT_WRAP, COUNTER_WRAP };
typedef struct {
    unsigned kind,id,serial;
    float offset,end,point[3];
} SaxCue;
typedef struct {
    unsigned serial,motion,drawn,high,phial,element;
    float step,frame,rail;
    float joint[12][3],basis[3][3][3];
    float inbound[3],yaw,hand[3];
    unsigned ready,count;
    SaxCue cue[24];
    unsigned strand;
    float spine[3],wrap_age;
    unsigned cast;
    float age,wrist[3],anchor[3],wire_frame;
} SaxFrame;
_Static_assert(sizeof(SaxCue)==32 && sizeof(SaxFrame)==1148,"ARM effect snapshot layout");
