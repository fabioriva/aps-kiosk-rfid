//#ifndef GLOBAL_H
//#define GLOBAL_H
//------------------------------------------------------------------------------
#include <wiringPi.h>
#include <pthread.h>
#include <time.h>
#include <sys/time.h>
#include <stdint.h>
#include "stdio.h"
#include <stdlib.h>
#include <string.h>
#include "def.h"
#include "gesttransponder.h"
//------------------------------------------------------------------------------
extern void SetTimeout(struct timespec* timeout, int32_t timeout_ms);
extern int8_t CheckTimeoutExpired(struct timespec timeout);
extern uint8_t NibbleToInt(uint8_t nh, uint8_t  nl);
extern void ResetDatiInput(void);
extern void BeepTessera(void);
//------------------------------------------------------------------------------
extern void LOG_I(char* str);
extern void LOG_W(char* str);
extern void LOG_E(char* str);
//------------------------------------------------------------------------------
#define DIM_BLOCCO_DATI_IN      32
//------------------------------------------------------------------------------
typedef union
{
	struct
	{
		uint8_t Uid[MAX_DIM_UID];
		uint8_t CodiceTessera[DIM_CODICE_TESSERA];
		uint8_t FlagTesseraPresente : 1;
		uint8_t NotUsed : 7;
		uint8_t DimUidTessera;
	}Struttura;
	uint8_t Buffer[DIM_BLOCCO_DATI_IN];
}TBloccoDatiInput;
//------------------------------------------------------------------------------
extern pthread_mutex_t mutex_transp;
extern TBloccoDatiInput BloccoDatiIn;
struct RfidTag {
    char json[250];
    uint8_t uid[MAX_DIM_UID];
    uint8_t uidSize;
};
void PublishTag();
void PublishInitializationCandidate(const uint8_t* uid, uint8_t uidSize);
bool TakeTag(RfidTag& tag);
bool InitializeTag(const RfidTag& tag, const char* code);
//------------------------------------------------------------------------------
//#endif /* GLOBAL_H */
