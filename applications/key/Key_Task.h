#ifndef __ORCH_KEY_H__
#define __ORCH_KEY_H__
#include <rtthread.h>

void Key_Init(void);
void Key_Scan(void);
void Key_Task(void *parameter);

#endif
