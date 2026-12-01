-- =====================================================================
-- CPLab 400 - Base de donnees SQLite du datalogger Festo
-- Fichier : C:\Festo\Data\Festo.db  (chemin configure dans le noeud
--           "sqlitedb" du flow Node-RED "Datalogger Festo")
-- Creation : sqlite3 C:\Festo\Data\Festo.db < database/schema.sql
-- (le flow peut aussi la creer via l'inject "Créer table mesures" du flow Datalogger Festo)
-- =====================================================================

CREATE TABLE IF NOT EXISTS mesures (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    date_heure  TEXT NOT NULL,   -- horodatage ISO 8601 UTC (reception Node-RED)
    equipement  TEXT NOT NULL,   -- 'production' | 'maintenance'
    topic_mqtt  TEXT NOT NULL,   -- ex. cplab/prod/st1/count, cplab/maint/m2/state
    donnees     TEXT NOT NULL    -- payload MQTT brut (JSON en texte)
);

-- Index conseilles pour l'API historique (tri par id / filtres)
CREATE INDEX IF NOT EXISTS idx_mesures_equipement ON mesures(equipement);
CREATE INDEX IF NOT EXISTS idx_mesures_date       ON mesures(date_heure);
