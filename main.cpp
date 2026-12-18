//--------------------------------------------------------------------------------------------------
#include "global.h"
#include "unix_rfid.h"
//--------------------------------------------------------------------------------------------------
int main(void)
{
	const char* path = getenv("RFID_SOCKET");
	const bool useSocket = path && *path;
	UnixRfid socket;
	if (useSocket && !socket.listen(path)) {
		perror("RFID_SOCKET");
		return 1;
	}

	wiringPiSetup();

	pinMode(BUZZER, OUTPUT);
	digitalWrite(BUZZER, HIGH); // buzzer attivo basso

	ResetDatiInput();

	FlagNewWrite = false;
	BufferWrite[0] = START_CAR;
	BufferWrite[1] = '0';
	BufferWrite[2] = '5';
	BufferWrite[3] = '0';
	BufferWrite[4] = '0';
	BufferWrite[5] = '6';
	BufferWrite[6] = '6';
	BufferWrite[7] = STOP_CAR;

	pthread_t id;
	if (pthread_create(&id, NULL, &GestTransponder, NULL) != 0) {
		LOG_E((char*)"Thread Transponder Not created!");
		return 1;
	}

	while (true) {
		char tag[250];
		const bool connected = !useSocket || socket.ready();
		const bool hasTag = TakeTag(tag);
		if (useSocket) {
			if (connected && hasTag && !socket.sendTag(tag)) {
				LOG_W((char*)"RFID socket: esito non ricevuto");
			}
		} else if (hasTag) {
			http_post(API_URL, API_PORT, tag);
		}
		delay(useSocket ? 50 : 500);
	}
	return 0;
}
//--------------------------------------------------------------------------------------------------
