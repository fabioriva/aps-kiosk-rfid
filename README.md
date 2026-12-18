To compile programs with wiringPi Library, you need to include wiringPi.h as well as link against wiringPi

```sh
git clone https://github.com/WiringPi/WiringPi.git
cd wiringPi
./build
```

## GPIO permissions on Raspberry Pi OS

WiringPi opens `/dev/gpiomem` to access the GPIO pins. Run the reader as a
user in the `gpio` group. If using PM2, check the user that runs its daemon.

```sh
id
ls -l /dev/gpiomem
```

If the user running the reader is missing from the `gpio` group, run the
following as that user, then log out and in again:

```sh
sudo usermod -aG gpio "$(id -un)"
```

Restart the PM2 daemon if it was started before the group change, so the
reader inherits the updated groups.

If the device is owned by `root:root`, or the group lacks read or write
permission, correct it for the current boot:

```sh
sudo chown root:gpio /dev/gpiomem
sudo chmod 0660 /dev/gpiomem
```

### Keep the permissions after reboot

If Raspberry Pi OS recreates the device with restrictive permissions, add an
udev rule to set the owner, group and mode whenever the device appears:

```sh
printf '%s\n' 'KERNEL=="gpiomem", OWNER="root", GROUP="gpio", MODE="0660"' |
  sudo tee /etc/udev/rules.d/99-zz-aps-kiosk-gpio.rules >/dev/null

sudo udevadm control --reload-rules
sudo udevadm trigger --action=change --sysname-match=gpiomem
sudo udevadm settle
ls -l /dev/gpiomem
```

The device should show `crw-rw----` with owner `root` and group `gpio`.
If PM2 manages the reader, run `pm2 restart aps-kiosk-rfid` and check
`pm2 status`. Pass a test card to confirm the reader works, then verify
the device permissions again after reboot.

## Lettura via socket Unix

Imposta la variabile d’ambiente `RFID_SOCKET` con un percorso assoluto
in una directory privata dell’utente che esegue il lettore.
Configura lo stesso percorso in `aps-kiosk/.env`. La variabile è
obbligatoria all’avvio del lettore. Il lettore invia una riga JSON con
`uid` e `data` e attende l’esito della gestione nel PLC.

## Inizializzazione tessere

Su MFRC630 il menu tecnico del kiosk può inizializzare una MIFARE Classic
1K/4K vergine o già scritta con le chiavi supportate. Per leggere il codice
delle tessere formattate durante l’uso ordinario, usa `ONLY_UID=false` e
`VERIFICA_CARD=true` in `def.h` e ricompila. I due flag possono restare così
anche durante l’inizializzazione. Una tessera priva di codice valido viene
segnalata al kiosk solo come candidata per l’inizializzazione.
Il lettore verifica che l’UID sia ancora quello rilevato, aggiorna il blocco
4 e lo rilegge. Il blocco delle chiavi e dei permessi resta intatto.
Il formato del blocco è `0xC9` seguito da `FppnnnnE` in ASCII, con `pp` codice
parcheggio e `nnnn` numero tessera. Gli altri byte del blocco sono conservati.
