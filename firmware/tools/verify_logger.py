#!/usr/bin/env python3
"""Verify CSV log file integrity (HMAC-SHA256 and legacy CRC32) and sequence continuity.

Security v2.2:
  - Cryptographic HMAC-SHA256 verification (RFC 2104)
  - Backward compatibility with legacy CRC32
  - Audit trail sequence continuity checks (no dropped or duplicate seq)
  - Uptime progression checks within each boot
"""
from __future__ import annotations
import argparse
from getpass import getpass
import hashlib
import hmac
from pathlib import Path
import zlib


def verify_row_integrity(base: str, signature: str, hmac_key: str | None, device_id: str | None) -> tuple[bool, str]:
    sig = signature.strip().upper()
    
    # Mode 1 : HMAC-SHA256 (64 caractères hexadécimaux)
    if len(sig) == 64:
        # Clé fournie en CLI ou clé par défaut de la spec v2.2
        keys_to_try = []
        if hmac_key:
            keys_to_try.append(hmac_key)
        else:
            keys_to_try.append("CPLab-Secret-HMAC-Key-v2.1")
            if device_id:
                keys_to_try.append(f"CPLab-Log-Key-{device_id}")

        for k in keys_to_try:
            calc_hmac = hmac.new(k.encode("utf-8"), base.encode("utf-8"), hashlib.sha256).hexdigest().upper()
            if sig.isascii() and hmac.compare_digest(calc_hmac, sig):
                return True, "HMAC-SHA256 valide"
        return False, f"HMAC-SHA256 invalide (reçu={sig[:8]}..., calculé={calc_hmac[:8]}...)"

    # Mode 2 : CRC32 historique (8 caractères hexadécimaux)
    if len(sig) == 8:
        if hmac_key is not None:
            return False, "CRC32 refusé : HMAC-SHA256 attendu avec une clé explicite"
        try:
            expected = int(sig, 16)
        except ValueError:
            return False, f"CRC hexadécimal invalide ({sig!r})"
        actual = zlib.crc32(base.encode("utf-8")) & 0xFFFFFFFF
        if actual == expected:
            return True, f"CRC32 valide ({actual:08X})"
        return False, f"CRC32 incorrect (lu={expected:08X}, calculé={actual:08X})"

    return False, f"Format d'intégrité inconnu (longueur {len(sig)}, attendu 64 pour HMAC ou 8 pour CRC)"


def verify(path: Path, hmac_key: str | None = None) -> tuple[int, list[str], dict[str, int]]:
    checked = 0
    errors: list[str] = []
    stats = {"hmac": 0, "crc32": 0}
    last_boot: int | None = None
    last_seq: int | None = None
    last_uptime: int | None = None

    with path.open("r", encoding="utf-8-sig", newline="") as stream:
        for line_no, raw in enumerate(stream, 1):
            row = raw.rstrip("\r\n")
            if not row or row.startswith("timestamp_utc;"):
                continue
            if ";" not in row:
                errors.append(f"Ligne {line_no}: séparateur ';' manquant")
                continue
            
            base, signature = row.rsplit(";", 1)
            parts = base.split(";")
            
            # Format attendu : 13 champs avant signature
            # timestamp_utc;uptime_ms;boot;seq;event_id;device;role;event;state;value1;value2;value3;details
            if len(parts) != 13:
                errors.append(f"Ligne {line_no}: {len(parts)} champs avant signature, 13 attendus")
                continue

            # 1. Vérification cryptographique / intégrité
            ok, msg = verify_row_integrity(base, signature, hmac_key, parts[5])
            if not ok:
                errors.append(f"Ligne {line_no}: {msg}")
            else:
                if len(signature.strip()) == 64:
                    stats["hmac"] += 1
                else:
                    stats["crc32"] += 1

            # 2. Vérification de continuité de séquence et cohérence temporelle
            try:
                uptime_ms = int(parts[1])
                boot_num = int(parts[2])
                seq_num = int(parts[3])

                if last_boot is not None and boot_num == last_boot:
                    # Même session de boot : seq doit s'incrémenter exactement de 1
                    if last_seq is not None and seq_num != last_seq + 1:
                        errors.append(
                            f"Ligne {line_no}: rupture de séquence détectée (boot {boot_num}, "
                            f"précédent seq={last_seq}, actuel seq={seq_num})"
                        )
                    if last_uptime is not None and uptime_ms < last_uptime:
                        errors.append(
                            f"Ligne {line_no}: régression d'uptime détectée "
                            f"(précédent={last_uptime}ms, actuel={uptime_ms}ms)"
                        )
                last_boot = boot_num
                last_seq = seq_num
                last_uptime = uptime_ms
            except ValueError:
                errors.append(f"Ligne {line_no}: uptime, boot ou seq invalide")

            checked += 1

    if not checked:
        errors.append("Aucune ligne de journal à vérifier")
    return checked, errors, stats


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Vérificateur d'intégrité cryptographique (HMAC-SHA256) et continuité de logs CPLab TAB5"
    )
    parser.add_argument("csv", nargs="+", type=Path, help="Fichiers CSV à vérifier")
    parser.add_argument("--key", type=str, default=None, help="Clé secrète HMAC-SHA256 personnalisée")
    parser.add_argument("--ask-key", action="store_true", help="Demander la clé HMAC en saisie masquée")
    args = parser.parse_args()
    if args.ask_key:
        if args.key is not None:
            parser.error("--ask-key et --key sont incompatibles")
        args.key = getpass("Clé HMAC de la tablette : ")
    if args.key == "":
        parser.error("la clé HMAC doit être renseignée")

    failed = False
    for file in args.csv:
        if not file.is_file():
            print(f"ERREUR {file}: fichier introuvable")
            failed = True
            continue
        count, errors, stats = verify(file, args.key)
        if errors:
            failed = True
            print(f"ECHEC {file}: {len(errors)} anomalie(s) sur {count} ligne(s)")
            for err in errors:
                print(f"  - {err}")
        else:
            tag = f"HMAC-SHA256 ({stats['hmac']})" if stats["hmac"] else f"CRC32 ({stats['crc32']})"
            print(f"OK {file}: {count} ligne(s) validée(s) [{tag}], intégrité et continuité confirmées")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
