/* frank-war2 engine: the AI script engine. */
#ifndef W2_AISCRIPT_H
#define W2_AISCRIPT_H

/* MAINDAT 1114; 0 on success */
int w2_ai_load(void);
/* "at map start", step 2: set up slots 0..7 and run each script once */
void w2_ai_scripts_start(void);
/* "every tick": the computer slots' scripts */
void w2_ai_scripts_run(void);

#endif
