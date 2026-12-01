// Serveur HTTPS local pour la supervision : node serve-https.js  ->  https://localhost:8443
"use strict";
const https = require("https");
const fs = require("fs");
const path = require("path");

const PORT = process.env.PORT || 8443;
const ROOT = __dirname;
const CERTS = path.join(__dirname, "..", "..", "broker", "certs"); // reorganisation du depot
const TYPES = { ".html": "text/html; charset=utf-8", ".js": "text/javascript", ".css": "text/css", ".png": "image/png", ".svg": "image/svg+xml", ".ico": "image/x-icon" };

https.createServer({
  key: fs.readFileSync(path.join(CERTS, "server.key")),
  cert: fs.readFileSync(path.join(CERTS, "server.crt")),
}, (req, res) => {
  let file = decodeURIComponent(req.url.split("?")[0]);
  if (file.endsWith("/")) file += "index.html";
  const full = path.join(ROOT, path.normalize(file));
  if (!full.startsWith(ROOT) || path.basename(full) === "serve-https.js") { res.writeHead(403); return res.end(); }
  fs.readFile(full, (err, data) => {
    if (err) { res.writeHead(404); return res.end("Not found"); }
    res.writeHead(200, { "Content-Type": TYPES[path.extname(full)] || "application/octet-stream" });
    res.end(data);
  });
}).listen(PORT, "0.0.0.0", () => console.log(`Supervision HTTPS : https://localhost:${PORT}`));
