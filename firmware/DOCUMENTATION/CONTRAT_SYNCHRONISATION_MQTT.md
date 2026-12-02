# Contrat de synchronisation différée

Les TAB5 enregistrent les événements en Flash et traitent les ACK. Le récepteur **CPLab Sync** est fourni dans [flows.json](../../nodered/flows.json). Le [protocole de recette](PROTOCOLE_TEST.md#5-continuité-hors-ligne-et-ack-avec-les-tab5) permet de vérifier les deux côtés.

## Topics

| Sens | Topic | Rôle |
|---|---|---|
| TAB5 → récepteur | `cplab/sync/prod-st1/event` | Journal différé de la tablette de production |
| TAB5 → récepteur | `cplab/sync/maint-m1/event` | Journal différé de la tablette de maintenance |
| Récepteur → TAB5 | `cplab/cmd/prod-st1/sync_ack` | Confirme un événement de production |
| Récepteur → TAB5 | `cplab/cmd/maint-m1/sync_ack` | Confirme un événement de maintenance |

## Payload envoyé par une TAB5

```json
{
  "event_id": "maint-m1-4-125",
  "timestamp_utc": "2026-11-05T09:30:00Z",
  "uptime_ms": 125000,
  "boot": 4,
  "seq": 125,
  "device": "maint-m1",
  "role": "maintenance",
  "event": "VIBRATION_SAMPLE",
  "state": "RUN",
  "value1": 3.2,
  "value2": 3.1,
  "value3": 0.12,
  "details": "virtual_activity=3.20,real_activity=3.10"
}
```

Les champs et valeurs réels varient selon l'événement et le rôle.

## ACK attendu

Après avoir reçu **et persisté** un événement, le récepteur publie sur le topic `sync_ack` de l'appareil concerné :

```json
{"event_id":"maint-m1-4-125"}
```

L'ACK doit reprendre exactement `event_id`. La TAB5 n'efface la ligne correspondante de sa file que lorsqu'elle reçoit cet ACK.

## Règles indispensables côté Node-RED

1. S'abonner à `cplab/sync/+/event`.
2. Dédupliquer les événements par appareil et identifiant. Le flow fourni garde les 5 000 derniers identifiants par appareil dans un cache périodiquement sauvegardé.
3. Persister l'événement avant de publier l'ACK.
4. Publier l'ACK sur `cplab/cmd/<device>/sync_ack` avec l'`event_id` reçu.
5. Si un événement déjà traité est reçu une deuxième fois, ne pas créer un doublon, mais renvoyer quand même son ACK.

La TAB5 publie une seule entrée à la fois et la renvoie toutes les 5 secondes sans ACK. C'est une livraison **au moins une fois**, pas une garantie « exactement une fois ». Un redémarrage peut aussi provoquer la répétition de quelques événements déjà reçus, puisque le curseur local est enregistré par lots de dix ACK. La déduplication serveur est donc obligatoire.

## ACL

Le compte de chaque tablette doit pouvoir écrire son topic `sync/<device>/event` et lire `cmd/<device>/sync_ack`. Le compte Node-RED doit pouvoir lire `sync/+/event` et écrire les deux topics `sync_ack`. Les comptes dédiés sont configurés dans [broker/acl](../../broker/acl). Node-RED accède au listener local 1883.

## Persistance et limites

Avec le flow fourni, l’écriture est effectuée dans `C:\Festo\Data\cplab_sync\events-AAAA-MM-JJ.ndjson`. Une retransmission reçue pendant l’écriture attend un nouvel essai. Après la fin de l’écriture, les doublons détectés reçoivent à nouveau un ACK. Un arrêt brutal avant la sauvegarde du cache ou une reprise au-delà de sa fenêtre peut entraîner un doublon dans le NDJSON. Le champ HMAC est conservé sans vérification côté récepteur.

En l’absence d’ACK, la TAB5 effectue jusqu’à cinq renvois espacés d’environ cinq secondes. Elle déplace ensuite l’événement en DLQ et journalise `SYNC_DLQ` / `RETRY_EXCEEDED` si la Flash permet l’écriture. L’entrée reste en attente si l’écriture échoue.
