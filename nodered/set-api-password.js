/**
 * Définit (ou remplace) le mot de passe d'un compte de l'API Node-RED.
 * Usage : node set-api-password.js [utilisateur]     (défaut : admin)
 * Le mot de passe est saisi sans écho et seul son hash scrypt est enregistré.
 */
const crypto = require("crypto");
const fs = require("fs");
const readline = require("readline");
const { USERS_FILE } = require("./api-auth.js");

const username = (process.argv[2] || "admin").toLowerCase();

function ask(question) {
    return new Promise(resolve => {
        const rl = readline.createInterface({ input: process.stdin, output: process.stdout, terminal: true });
        rl._writeToOutput = s => { if (s.includes(question)) rl.output.write(s); };
        rl.question(question, answer => { rl.close(); process.stdout.write("\n"); resolve(answer); });
    });
}

(async () => {
    const p1 = await ask(`Mot de passe pour "${username}" (le même que le compte MQTT) : `);
    const p2 = await ask("Confirmez le mot de passe : ");
    if (!p1) { console.error("Mot de passe vide, abandon."); process.exit(1); }
    if (p1 !== p2) { console.error("Les mots de passe ne correspondent pas, abandon."); process.exit(1); }

    let users = {};
    try { users = JSON.parse(fs.readFileSync(USERS_FILE, "utf8")); } catch (e) {}
    const salt = crypto.randomBytes(16);
    users[username] = { salt: salt.toString("hex"), hash: crypto.scryptSync(p1, salt, 64).toString("hex") };
    fs.writeFileSync(USERS_FILE, JSON.stringify(users, null, 2), { mode: 0o600 });
    console.log(`Mot de passe enregistré pour "${username}" dans ${USERS_FILE}. Redémarrez Node-RED si nécessaire (pas obligatoire : le fichier est relu à chaque requête).`);
})();
