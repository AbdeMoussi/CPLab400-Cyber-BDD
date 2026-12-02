const assert = require("node:assert/strict");
const fs = require("node:fs/promises");
const os = require("node:os");
const path = require("node:path");
const test = require("node:test");
const flows = require("./flows.json");

const receiver = flows.find(node => node.id === "cplabs_dedup");
const AsyncFunction = Object.getPrototypeOf(async function () {}).constructor;
const receive = new AsyncFunction("msg", "node", "flow", "context", "global", "env", receiver.func);

async function fixture(t) {
    const root = await fs.mkdtemp(path.join(os.tmpdir(), "cplab-sync-"));
    t.after(() => fs.rm(root, { recursive: true, force: true }));
    const directory = path.join(root, "events");
    const flowValues = new Map();
    const contextValues = new Map();
    const flow = { get: key => flowValues.get(key), set: (key, value) => flowValues.set(key, value) };
    const context = { get: key => contextValues.get(key), set: (key, value) => contextValues.set(key, value) };
    new Function("context", receiver.initialize)(context);

    const message = {
        topic: "cplab/sync/bench-sync/event",
        payload: { device: "bench-sync", event_id: "bench-sync-1", event: "BENCH_TEST" }
    };
    return {
        directory,
        receive: () => receive(message, { status() {} }, flow, context, { get: () => fs }, { get: () => directory }),
        async rows() {
            const files = await fs.readdir(directory);
            assert.equal(files.length, 1);
            const content = await fs.readFile(path.join(directory, files[0]), "utf8");
            return content.trim().split("\n").map(line => JSON.parse(line));
        }
    };
}

test("un doublon pendant l’écriture ne déclenche ni nouvel append ni ACK anticipé", async t => {
    const bench = await fixture(t);
    const [ack, pendingDuplicate] = await Promise.all([bench.receive(), bench.receive()]);
    assert.equal(pendingDuplicate, null);
    assert.deepEqual(ack, {
        topic: "cplab/cmd/bench-sync/sync_ack",
        payload: '{"event_id":"bench-sync-1"}',
        qos: 1,
        retain: false
    });
    assert.deepEqual(await bench.receive(), ack);
    assert.deepEqual((await bench.rows()).map(row => row.event_id), ["bench-sync-1"]);
});

test("une écriture refusée laisse le même événement réessayable", async t => {
    const bench = await fixture(t);
    await fs.writeFile(bench.directory, "Bloque la création du répertoire");
    await assert.rejects(bench.receive());
    await fs.unlink(bench.directory);
    assert.ok(await bench.receive());
    assert.equal((await bench.rows()).length, 1);
});
