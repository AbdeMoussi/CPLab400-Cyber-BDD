-- Requetes utiles sur Festo.db (sqlite3 C:\Festo\Data\Festo.db)

-- Requete utilisee par l'API GET /api/festo/historique?limit=N (N borne a 1..500)
SELECT id, date_heure, equipement, topic_mqtt, donnees
FROM mesures ORDER BY id DESC LIMIT 100;

-- Volume par equipement
SELECT equipement, COUNT(*) AS nb, MIN(date_heure), MAX(date_heure)
FROM mesures GROUP BY equipement;

-- Dernier compteur de chaque poste de production
SELECT topic_mqtt, json_extract(donnees, '$.count') AS count, MAX(date_heure) AS dernier
FROM mesures WHERE topic_mqtt LIKE 'cplab/prod/st%/count' GROUP BY topic_mqtt;

-- Passages en panne (ABNORMAL) par machine de maintenance
SELECT topic_mqtt, COUNT(*) AS nb_abnormal
FROM mesures
WHERE topic_mqtt LIKE 'cplab/maint/%/state' AND json_extract(donnees, '$.state') = 'ABNORMAL'
GROUP BY topic_mqtt;

-- Purge des donnees de plus de 30 jours
-- DELETE FROM mesures WHERE date_heure < strftime('%Y-%m-%dT%H:%M:%fZ', 'now', '-30 days');
