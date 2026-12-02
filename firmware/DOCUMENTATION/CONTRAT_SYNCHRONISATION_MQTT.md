# Contrat de synchronisation différée (à raccorder côté récepteur)

Cette documentation décrit uniquement le contrat nécessaire pour que les deux TAB5 v2 puissent vider leur file locale après une coupure. Le firmware de la tablette implémente l'enregistrement, l'envoi, les tentatives et le traitement des ACK. Il ne modifie pas les flows Node-RED.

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
2. Dédupliquer sur `event_id` (clé unique dans la base ou la table d'historique).
3. Persister l'événement avant de publier l'ACK.
4. Publier l'ACK sur `cplab/cmd/<device>/sync_ack` avec l'`event_id` reçu.
5. Si un événement déjà traité est reçu une deuxième fois, ne pas créer un doublon, mais renvoyer quand même son ACK.

La TAB5 publie une seule entrée à la fois et la renvoie toutes les 5 secondes sans ACK. C'est une livraison **au moins une fois**, pas une garantie « exactement une fois ». Un redémarrage peut aussi provoquer la répétition de quelques événements déjà reçus, puisque le curseur local est enregistré par lots de dix ACK. La déduplication serveur est donc obligatoire.

## ACL

Le compte de chaque tablette doit pouvoir écrire son topic `sync/<device>/event` et lire `cmd/<device>/sync_ack`. Le compte Node-RED doit pouvoir lire `sync/+/event` et écrire les deux topics `sync_ack`. Un exemple est fourni dans `SECURITE_MQTT/acl.example`.

Sans flow récepteur qui écrit l'événement et retourne l'ACK, la TAB5 conserve sa file et réessaie. Elle ne peut pas garantir seule l'enregistrement dans un serveur externe.
