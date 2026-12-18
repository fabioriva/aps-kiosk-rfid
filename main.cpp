//--------------------------------------------------------------------------------------------------
#include "global.h"
#include "unix_rfid.h"
#include <string>
//--------------------------------------------------------------------------------------------------
static const char* InitializationCode(const std::string& response)
{
	constexpr char prefix[] = "{\"initialize\":\"";
	constexpr size_t offset = sizeof(prefix) - 1;
	constexpr size_t end = offset + NUM_BYTE_TESSERA - 1;
	if (response.size() != end + 3 || response.compare(0, offset, prefix) != 0
		|| response[offset] != START_CAR || response.compare(end, 3, "E\"}") != 0
		|| response.find_first_not_of("0123456789", offset + 1) != end) return nullptr;
	return response.c_str() + offset;
}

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

	pthread_t id;
	if (pthread_create(&id, NULL, &GestTransponder, NULL) != 0) {
		LOG_E((char*)"Thread Transponder Not created!");
		return 1;
	}

	while (true) {
		RfidTag tag;
		const bool connected = socket.ready();
		if (TakeTag(tag) && connected) {
			std::string response;
			if (!socket.exchange(tag.json, response)) {
				LOG_W((char*)"RFID socket: esito non ricevuto");
			} else if (const char* code = InitializationCode(response)) {
				const bool written = InitializeTag(tag, code);
				socket.exchange(written ? "{\"initialized\":true}" : "{\"initialized\":false}", response);
				if (written) BeepTessera();
			}
		}
		delay(50);
	}
	return 0;
}
//--------------------------------------------------------------------------------------------------
