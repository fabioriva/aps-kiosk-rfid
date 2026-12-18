//--------------------------------------------------------------------------------------------------
#include "global.h"
#include "unix_rfid.h"
//--------------------------------------------------------------------------------------------------
int main(void)
{
	const char* path = getenv("RFID_SOCKET");
	if (!path || !*path) {
		fputs("Imposta RFID_SOCKET con il percorso assoluto del socket Unix.\n", stderr);
		return 1;
	}

	UnixRfid socket;
	if (!socket.listen(path)) {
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
		const bool connected = socket.ready();
		if (TakeTag(tag) && connected && !socket.sendTag(tag)) {
			LOG_W((char*)"RFID socket: esito non ricevuto");
		}
		delay(50);
	}
	return 0;
}
//--------------------------------------------------------------------------------------------------
