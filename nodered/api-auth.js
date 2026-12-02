/**
 * Authentification HTTP Basic pour les endpoints /api/ de Node-RED.
 * Les mots de passe sont stockés sous forme de hash scrypt dans api-users.json
 * (généré par set-api-password.js). Aucun mot de passe en clair sur le disque.
 */
const crypto = require("crypto");
const fs = require("fs");
const path = require("path");

const USERS_FILE = path.join(__dirname, "api-users.json");
const PROTECTED_PREFIX = "/api/";
const ALLOWED_ORIGINS = ["null"]; // "null" = page ouverte en file:// (double-clic sur index.html)
const MAX_FAILURES = 5;
const LOCK_MS = 60 * 1000;

const failures = new Map(); // ip -> { count, until }

function loadUsers() {
    try { return JSON.parse(fs.readFileSync(USERS_FILE, "utf8")); }
    catch (e) { return null; }
}

function verify(users, username, password) {
    const u = Object.hasOwn(users, username) ? users[username] : null;
    // Hash factice si l'utilisateur est inconnu : même durée de calcul dans les deux cas.
    const salt = Buffer.from(u ? u.salt : "00".repeat(16), "hex");
    const expected = Buffer.from(u ? u.hash : "00".repeat(64), "hex");
    const actual = crypto.scryptSync(password, salt, expected.length);
    return !!u && crypto.timingSafeEqual(actual, expected);
}

function corsHeaders(req, res) {
    const origin = req.headers.origin;
    if (origin && ALLOWED_ORIGINS.includes(origin)) {
        res.setHeader("Access-Control-Allow-Origin", origin);
        res.setHeader("Vary", "Origin");
    }
}

function reject(req, res, status, message) {
    corsHeaders(req, res); // sinon le navigateur masque le 401 derrière une "NetworkError"
    if (status === 401) res.setHeader("WWW-Authenticate", 'Basic realm="Festo API", charset="UTF-8"');
    res.status(status).json({ error: message });
}

function middleware(req, res, next) {
    if (!req.path.toLowerCase().startsWith(PROTECTED_PREFIX)) return next();

    const ip = req.ip;
    const f = failures.get(ip);
    if (f && f.until > Date.now()) return reject(req, res, 429, "Trop de tentatives, réessayez dans une minute");

    const users = loadUsers();
    if (!users) return reject(req, res, 503, "API non configurée : lancez set-api-password.js");

    const header = req.headers.authorization || "";
    const m = /^Basic\s+([A-Za-z0-9+/=]+)$/.exec(header);
    if (m) {
        const decoded = Buffer.from(m[1], "base64").toString("utf8");
        const sep = decoded.indexOf(":");
        if (sep > 0 && verify(users, decoded.slice(0, sep), decoded.slice(sep + 1))) {
            failures.delete(ip);
            return next();
        }
    }

    const count = (f ? f.count : 0) + 1;
    failures.set(ip, count >= MAX_FAILURES ? { count: 0, until: Date.now() + LOCK_MS } : { count, until: 0 });
    return reject(req, res, 401, "Authentification requise");
}

module.exports = { middleware, ALLOWED_ORIGINS, USERS_FILE };
