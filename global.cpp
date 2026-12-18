#include "global.h"
#include <mutex>
//--------------------------------------------------------------------------------------------------
pthread_mutex_t mutex_transp = PTHREAD_MUTEX_INITIALIZER;
TBloccoDatiInput BloccoDatiIn;
static std::mutex tagMutex;
static RfidTag pendingTag;

void PublishTag()
{
    const auto& card = BloccoDatiIn.Struttura;
    char uid[2 * MAX_DIM_UID + 1]{};
    char data[2 * DIM_CODICE_TESSERA + 1]{};
    for (size_t i = 0; i < card.DimUidTessera && i < MAX_DIM_UID; ++i) {
        snprintf(uid + 2 * i, 3, "%02X", static_cast<unsigned>(card.Uid[i]));
    }
    for (size_t i = 0; i < DIM_CODICE_TESSERA; ++i) {
        snprintf(data + 2 * i, 3, "%02X", static_cast<unsigned>(card.CodiceTessera[i]));
    }

    std::lock_guard<std::mutex> lock(tagMutex);
    pendingTag.uidSize = card.DimUidTessera;
    memcpy(pendingTag.uid, card.Uid, sizeof(pendingTag.uid));
    snprintf(pendingTag.json, sizeof(pendingTag.json), "{ \"uid\": \"%s\", \"data\": \"%s\" }", uid, data);
}

bool TakeTag(RfidTag& tag)
{
    std::lock_guard<std::mutex> lock(tagMutex);
    if (!pendingTag.json[0]) return false;
    tag = pendingTag;
    pendingTag.json[0] = '\0';
    return true;
}
//--------------------------------------------------------------------------------------------------
void SetTimeout(struct timespec* timeout, int32_t timeout_ms)
{
	int32_t val_nsec;
	struct timespec now;
	clock_gettime(CLOCK_REALTIME, &now);
	val_nsec = ((int32_t)now.tv_nsec + ((timeout_ms % 1000) * 1000000));
	if (val_nsec >= 1000000000)
	{
		timeout->tv_nsec = (val_nsec % 1000000000);
		timeout->tv_sec = (now.tv_sec + 1 + (timeout_ms / 1000));
	}
	else
	{
		timeout->tv_nsec = val_nsec;
		timeout->tv_sec = now.tv_sec + (timeout_ms / 1000);
	}
}
//--------------------------------------------------------------------------------------------------
int8_t CheckTimeoutExpired(struct timespec timeout)
{
	struct timespec now;
	clock_gettime(CLOCK_REALTIME, &now);
	if (now.tv_sec > timeout.tv_sec)
	{
		return 1;
	}
	else
	{
		if (now.tv_sec == timeout.tv_sec)
		{
			if (now.tv_nsec >= timeout.tv_nsec)
			{
				return 1;
			}
		}
	}
	return 0;
}
//--------------------------------------------------------------------------------------------------
void ResetDatiInput(void)
{
	uint8_t i;
	for (i = 0; i < DIM_BLOCCO_DATI_IN; i++)
	{
		BloccoDatiIn.Buffer[i] = 0;
	}
}
//--------------------------------------------------------------------------------------------------
uint8_t NibbleToInt(uint8_t nh, uint8_t nl)
{
	uint8_t valh, vall;
	if ((nh >= '0') && (nh <= '9'))
	{
		valh = uint8_t(nh - '0');
	}
	else
	{
		if ((nh >= 'A') && (nh <= 'F'))
		{
			valh = uint8_t(nh - 'A' + 10);
		}
		else if ((nh >= 'a') && (nh <= 'f'))
		{
			valh = uint8_t(nh - 'a' + 10);
		}
		else valh = 0;
	}
	if ((nl >= '0') && (nl <= '9'))
	{
		vall = uint8_t(nl - '0');
	}
	else
	{
		if ((nl >= 'A') && (nl <= 'F'))
		{
			vall = uint8_t(nl - 'A' + 10);
		}
		else if ((nl >= 'a') && (nl <= 'f'))
		{
			vall = uint8_t(nl - 'a' + 10);
		}
		else vall = 0;
	}
	return uint8_t((valh << 4) + vall);
}
//-------------------------------------------------------------------------------------------------
void BeepTessera(void)
{
	// buzzer attivo basso
	digitalWrite(BUZZER, LOW);
	delay(250);
	digitalWrite(BUZZER, HIGH);
}
//--------------------------------------------------------------------------------------------------
void LOG_I(char* str)
{
#if(LOG_I_ENABLED == true)
	printf("I - %s\r\n", str);
#endif
}
//--------------------------------------------------------------------------------------------------
void LOG_W(char* str)
{
#if(LOG_W_ENABLED == true)
	printf("W - %s\r\n", str);
#endif
}
//--------------------------------------------------------------------------------------------------
void LOG_E(char* str)
{
#if(LOG_E_ENABLED == true)
	printf("E - %s\r\n", str);
#endif
}
//--------------------------------------------------------------------------------------------------
