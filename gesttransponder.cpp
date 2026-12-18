//--------------------------------------------------------------------------------------------------
#include "global.h"
#include <initializer_list>
#if(MFRC522 == true)
#include "mfrc522.h"
#endif
#if(MFRC630 == true)
#include "mfrc630.h"
static Uid LastPolledUid{};
#endif
//--------------------------------------------------------------------------------------------------
#define TEMPO_RESET_TRANSPONDER_MS  25000
//--------------------------------------------------------------------------------------------------
static struct timespec TimerLetturaTransponderMs;
//-------------------------------------------------------------------------------------------------
// MIFARE 1K - 1024 byte in 16 settori di 4 blocchi di 16 byte (blocco 4 di ogni settore contiene key A, key B e flag di accesso)
//-------------------------------------------------------------------------------------------------
const byte KEY_A[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };	// key_a default
const byte KEY_B[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };	// key_b default
//-------------------------------------------------------------------------------------------------
#define BLOCK_DATI              4
#define BLOCK_SEC_DATI          7
//-------------------------------------------------------------------------------------------------
static void CalcolaKeyA(MIFARE_Key* key)
{
	key->keyByte[0] = KEY_A[0];
	key->keyByte[1] = KEY_A[1];
	key->keyByte[2] = KEY_A[2];
	key->keyByte[3] = KEY_A[3];
	key->keyByte[4] = KEY_A[4];
	key->keyByte[5] = KEY_A[5];
}
//-------------------------------------------------------------------------------------------------
static void CalcolaKeyB(MIFARE_Key* key)
{
	key->keyByte[0] = KEY_B[0];
	key->keyByte[1] = KEY_B[1];
	key->keyByte[2] = KEY_B[2];
	key->keyByte[3] = KEY_B[3];
	key->keyByte[4] = KEY_B[4];
	key->keyByte[5] = KEY_B[5];
}
//-------------------------------------------------------------------------------------------------
byte IsTesseraPresente(void)
{
	static byte TesseraPresente = false, OldTesseraPresente = false;
	if (CheckTimeoutExpired(TimerLetturaTransponderMs) == 1)
	{
		pthread_mutex_lock(&mutex_transp);
#if(MFRC522 == true)
		// interrogo scheda ogni 250ms - circa 2 ms se no carta, circa 64 ms se carta presente
		PCD_AntennaOn();
		TesseraPresente = false;
		if (PICC_IsNewCardPresent() == true)
		{
			if (PICC_ReadCardSerial() == true)
			{
				TesseraPresente = true;
			}
		}
		PICC_ReadCardSerial();		// TRUCCO PER RESETTARE LETTURA NUOVA CARD
		PICC_HaltA();               // Halt PICC
		PCD_StopCrypto1();          // Stop encryption on PCD
#endif
#if(MFRC630 == true)
		// interrogo scheda ogni 250ms - circa 20ms
		TesseraPresente = false;
		if (mfrc630_MF_ready(&LastPolledUid))
		{
			TesseraPresente = true;
		}
#endif
		pthread_mutex_unlock(&mutex_transp);
		OldTesseraPresente = TesseraPresente;
		SetTimeout(&TimerLetturaTransponderMs, 250);
	}
	return OldTesseraPresente;
}
//-------------------------------------------------------------------------------------------------
byte IsLeggiDatiTransponder(void)
{
	pthread_mutex_lock(&mutex_transp);
#if(MFRC522 == true)
	MIFARE_Key key;
	byte size, i, blockaddr, BufferAreaDati[18];
	byte TesseraPresente = false;
	if (PICC_IsNewCardPresent() == true)
	{
		if (PICC_ReadCardSerial() == true && mfrc522.uid.size > 0 && mfrc522.uid.size <= MAX_DIM_UID)
		{
			TesseraPresente = true;
			for (i = 0; i < MAX_DIM_UID; i++)
				BloccoDatiIn.Struttura.Uid[i] = 0;
			for (i = 0; i < mfrc522.uid.size; i++)
				BloccoDatiIn.Struttura.Uid[i] = mfrc522.uid.uidByte[i];
			for (i = 0; i < DIM_CODICE_TESSERA; i++)
				BloccoDatiIn.Struttura.CodiceTessera[i] = 0;
			BloccoDatiIn.Struttura.DimUidTessera = mfrc522.uid.size;
			if (mfrc522.uid.size == DIM_UID_CLASSIC)
			{
				// se è un mifare classic prova a leggere il codice tessera

				CalcolaKeyA(&key);
				// lettura area dati
				if (PCD_Authenticate(PICC_CMD_MF_AUTH_KEY_A, BLOCK_SEC_DATI, &key, &(mfrc522.uid)) == STATUS_OK)
				{
					size = sizeof(BufferAreaDati);
					blockaddr = BLOCK_DATI;
					if (MIFARE_Read(blockaddr, BufferAreaDati, &size) == STATUS_OK)
					{
						if (VERIFICA_CARD == true) {
							if ((BufferAreaDati[0] == CHECK_CAR) &&
								(BufferAreaDati[1] == START_CAR) &&
								(BufferAreaDati[DIM_CODICE_TESSERA * 2] == STOP_CAR))
							{
								for (i = 0; i < DIM_CODICE_TESSERA; i++)
									BloccoDatiIn.Struttura.CodiceTessera[i] = NibbleToInt(BufferAreaDati[1 + i * 2], BufferAreaDati[2 + i * 2]);
							}
							else
							{
								for (i = 0; i < DIM_CODICE_TESSERA; i++)
									BloccoDatiIn.Struttura.CodiceTessera[i] = 0;
							}
						}
						else
						{
							for (i = 0; i < DIM_CODICE_TESSERA; i++)
								BloccoDatiIn.Struttura.CodiceTessera[i] = BufferAreaDati[1 + i];
						}
					}
				}
			}
		}
	}
	PICC_ReadCardSerial();		// TRUCCO PER RESETTARE LETTURA NUOVA CARD
	PICC_HaltA();               // Halt PICC
	PCD_StopCrypto1();          // Stop encryption on PCD
#endif
#if(MFRC630 == true)
	Uid uid;
	MIFARE_Key key;
	byte size, i, diffzero, BufferAreaDati[18];
	byte TesseraPresente = false, fine, numretray;
	if (mfrc630_MF_ready(&uid) && uid.size > 0 && uid.size <= MAX_DIM_UID)
	{
		for (i = 0; i < MAX_DIM_UID; i++)
			BloccoDatiIn.Struttura.Uid[i] = 0;
		diffzero = false;
		for (i = 0; i < uid.size; i++)
		{
			BloccoDatiIn.Struttura.Uid[i] = uid.uidByte[i];
			if (uid.uidByte[i] != 0)
				diffzero = true;
		}
		for (i = 0; i < DIM_CODICE_TESSERA; i++)
			BloccoDatiIn.Struttura.CodiceTessera[i] = 0;
		if (diffzero == true)
		{
			BloccoDatiIn.Struttura.DimUidTessera = uid.size;
			if (ONLY_UID == true)
			{
				// se solo uid considero subito tessera presente e non leggo contenuto tesssera
				TesseraPresente = true;
			}
			else
			{
				// altrimenti considera valida solo se riesce a leggere contenuto valido
				if (uid.size == DIM_UID_CLASSIC)
				{
					// tenta lettura tessera per 3 volte
					numretray = 0;
					fine = false;
					while (fine == false)
					{
						// se è un mifare classic prova a leggere il codice tessera
						CalcolaKeyA(&key);
						// lettura area dati
						mfrc630_cmd_load_key(key.keyByte);  // load into the key buffer
						if (mfrc630_MF_auth(uid.uidByte, MFRC630_MF_AUTH_KEY_A, BLOCK_SEC_DATI))
						{
							size = mfrc630_MF_read_block(BLOCK_DATI, BufferAreaDati);
							if (size == 16)
							{
								if (VERIFICA_CARD == true) {
									if ((BufferAreaDati[0] == CHECK_CAR) &&
										(BufferAreaDati[1] == START_CAR) &&
										(BufferAreaDati[DIM_CODICE_TESSERA * 2] == STOP_CAR))
									{
										for (i = 0; i < DIM_CODICE_TESSERA; i++)
											BloccoDatiIn.Struttura.CodiceTessera[i] = NibbleToInt(BufferAreaDati[1 + i * 2], BufferAreaDati[2 + i * 2]);
									}
									else
									{
										for (i = 0; i < DIM_CODICE_TESSERA; i++)
											BloccoDatiIn.Struttura.CodiceTessera[i] = 0;
									}
								}
								else
								{
									for (i = 0; i < DIM_CODICE_TESSERA; i++)
										BloccoDatiIn.Struttura.CodiceTessera[i] = BufferAreaDati[1 + i];
								}
							}
						}
						diffzero = false;
						for (i = 0; i < DIM_CODICE_TESSERA; i++)
						{
							if (BloccoDatiIn.Struttura.CodiceTessera[i] != 0)
								diffzero = true;
						}
						if (diffzero == true)
						{
							TesseraPresente = true;
							fine = true;
						}
						else
						{
							numretray++;
							if (numretray > 3)
								fine = true;
						}
						mfrc630_MF_deauth();  // be sure to call this after an authentication!
					}
				}
			}
		}
		mfrc630_MF_deauth();  // be sure to call this after an authentication!
	}
#endif
	pthread_mutex_unlock(&mutex_transp);
	return TesseraPresente;
}
//-------------------------------------------------------------------------------------------------
bool InitializeTag(const RfidTag& tag, const char* code)
{
#if(MFRC630 == true)
    pthread_mutex_lock(&mutex_transp);
    bool written = false;
    for (const auto auth : {MFRC630_MF_AUTH_KEY_A, MFRC630_MF_AUTH_KEY_B}) {
        Uid target{};
        if (!mfrc630_iso14443a_WUPA_REQA(MFRC630_ISO14443_CMD_WUPA)) break;
        target.size = mfrc630_iso14443a_select(target.uidByte, &target.sak);
        if (target.size != tag.uidSize || memcmp(target.uidByte, tag.uid, tag.uidSize) != 0
            || (target.sak != 0x08 && target.sak != 0x18)) {
            mfrc630_MF_deauth();
            break;
        }

        MIFARE_Key key;
        if (auth == MFRC630_MF_AUTH_KEY_A) CalcolaKeyA(&key);
        else CalcolaKeyB(&key);
        mfrc630_cmd_load_key(key.keyByte);

        uint8_t block[16];
        if (mfrc630_MF_auth(target.uidByte, auth, BLOCK_SEC_DATI)
            && mfrc630_MF_read_block(BLOCK_DATI, block) == sizeof(block)) {
            block[0] = CHECK_CAR;
            memcpy(block + 1, code, NUM_BYTE_TESSERA);
            if (mfrc630_MF_write_block(BLOCK_DATI, block) == sizeof(block)) {
                uint8_t verified[16];
                written = mfrc630_MF_read_block(BLOCK_DATI, verified) == sizeof(verified)
                    && memcmp(block, verified, sizeof(block)) == 0;
                mfrc630_MF_deauth();
                break;
            }
        }
        mfrc630_MF_deauth();
    }
    pthread_mutex_unlock(&mutex_transp);
    return written;
#else
    return false;
#endif
}
//-------------------------------------------------------------------------------------------------
void* GestTransponder(void* args) {
	struct timespec TimerResetTransponderMs;
	uint8_t i = 0, OldTesseraPresente = false;
	static uint8_t TesseraOk = 0;

	delay(1);
	LOG_I((char*)"Inizializza Transponder");
	SetTimeout(&TimerLetturaTransponderMs, 1);
	pthread_mutex_lock(&mutex_transp);
#if(MFRC522 == true)
	PCD_Init(); 		// Init MFRC522 card
#endif
#if(MFRC630 == true)
	uint8_t init_ok = false;
	while (init_ok == false)
	{
		if (mfrc630_iso_14443A_init() == true)
			init_ok = true;
		else
		{
			LOG_E((char*)"Transponder NON Ok!!!");
			delay(3000);
		}
	}
#endif
	pthread_mutex_unlock(&mutex_transp);
	LOG_I((char*)"Transponder Ok\r\n");

	/*
		char str[128], tempstr[10];
		while(true)
		{
			if(PICC_IsNewCardPresent() == true)	// card presente
			{
				strcpy(str, "1");
				if(PICC_ReadCardSerial() == true)
				{
					strcat(str," ");
					for(i=0;i<mfrc522.uid.size;i++)
					{
					sprintf(tempstr, "%02x", mfrc522.uid.uidByte[i]);
					strcat(str, tempstr);;
					}
				}
				PICC_ReadCardSerial();
			}
			else	strcat(str, "0");
			strcat(str, "Ant:");
			sprintf(tempstr, "%02x", PCD_GetAntennaGain());
			strcat(str, tempstr);
			LOG_I(str);
			PICC_HaltA();		// Halt PICC
			PCD_StopCrypto1();	// Stop encryption on PCD
			sleep(1);
		}*/
	OldTesseraPresente = !IsTesseraPresente();
	SetTimeout(&TimerResetTransponderMs, TEMPO_RESET_TRANSPONDER_MS);
	while (true)
	{
		delay(25);
		byte transponder_attuale = IsTesseraPresente(); // Leggi l'antenna UNA sola volta

		if (transponder_attuale != OldTesseraPresente)
		{
			TesseraOk = false;
			OldTesseraPresente = transponder_attuale; // Usa la variabile salvata
			SetTimeout(&TimerResetTransponderMs, TEMPO_RESET_TRANSPONDER_MS);

			if (OldTesseraPresente == true)
			{
				//prova 10 volte lettura tessera
				for (i = 0; i < 10; i++)
				{
					if (IsTesseraPresente() == true)
					{
						if (IsLeggiDatiTransponder() == true)
						{
							SetTimeout(&TimerResetTransponderMs, TEMPO_RESET_TRANSPONDER_MS);
							TesseraOk = true;
							BloccoDatiIn.Struttura.FlagTesseraPresente = true;
							PublishTag();
							BeepTessera();
							break;
						}
					}
					else
					{
						delay(25);
					}
				}
			}
			if (TesseraOk == true)
				BloccoDatiIn.Struttura.FlagTesseraPresente = true;
			else BloccoDatiIn.Struttura.FlagTesseraPresente = false;
			if (TesseraOk == false)
			{
				// se tessera non presente invia tutti 0
				for (i = 0; i < MAX_DIM_UID; i++)
					BloccoDatiIn.Struttura.Uid[i] = 0x00;
				for (i = 0; i < DIM_CODICE_TESSERA; i++)
					BloccoDatiIn.Struttura.CodiceTessera[i] = 0x00;
#if(MFRC630 == true)
				if (OldTesseraPresente && LastPolledUid.size > 0 && LastPolledUid.size <= MAX_DIM_UID)
				{
					PublishInitializationCandidate(LastPolledUid.uidByte, LastPolledUid.size);
					continue; // Attende che la tessera venga rimossa prima di ripubblicarla.
				}
#endif
				OldTesseraPresente = false; // azzera old tessera in modo da ritentare lettura
			}
		}
		if (TesseraOk == false && !OldTesseraPresente)
		{
			// ogni 25 secondi reset lettore transponder se tessera non presente
			if (CheckTimeoutExpired(TimerResetTransponderMs) == 1)
			{
				SetTimeout(&TimerResetTransponderMs, TEMPO_RESET_TRANSPONDER_MS);
				pthread_mutex_lock(&mutex_transp);
				PCD_ReInit();           // 160 ms
				pthread_mutex_unlock(&mutex_transp);
			}
		}
	}
}
//--------------------------------------------------------------------------------------------------