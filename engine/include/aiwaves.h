/* frank-war2 engine: the AI's strategy step. */
#ifndef W2_AIWAVES_H
#define W2_AIWAVES_H

/* "at map start": the unit values, sector types and first power map */
void w2_ai_strategy_init(void);

void w2_ai_power_map(void);
/* the power map and the attack waves */
void w2_ai_strategy_run(void);

void w2_ai_last_stand(int slot);

#endif
