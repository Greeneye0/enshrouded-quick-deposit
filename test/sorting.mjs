// Run with the dev build in a world and the default tier2Order. No real chest is read or changed.
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { createRequire } from "node:module";
import { fileURLToPath } from "node:url";

const server = new URL("../tools/mcp/server.mjs", import.meta.url);
const require = createRequire(server);
const { Client } = require("@modelcontextprotocol/sdk/client/index.js");
const { StdioClientTransport } = require("@modelcontextprotocol/sdk/client/stdio.js");
const cases = JSON.parse(readFileSync(new URL("fixtures/sorting.json", import.meta.url), "utf8"));
const client = new Client({name: "quick-deposit-sorting", version: "1"});
await client.connect(new StdioClientTransport({
  command: process.execPath, args: [fileURLToPath(server)], env: process.env
}));
try {
  for (const {asset, expected, args} of cases) {
    const response = await client.callTool({
      name: "enshrouded_call", arguments: {op: "sort_preview", args}
    });
    const text = response.content[0].text;
    assert.ok(!response.isError, text);
    const result = JSON.parse(text);
    assert.equal(result.asset, asset);
    assert.equal(result.preference, args.preference);
    assert.equal(result.index, expected, JSON.stringify({args, result}));
  }
  console.log(`${cases.length} live destination checks passed`);
  // Slot 1 was marked before another stack arrived in slot 0. Merging must
  // preserve the selected quantity even if no separate stack remains.
  for (const selected of [false, true]) {
    for (const [marked, incoming, merge] of [[50, 50, false], [50, 20, false], [50, 80, false], [50, 20, true]]) {
      const args = { itemId: 3316218728, selected, marked, incoming, merge };
      const response = await client.callTool({
        name: "enshrouded_call", arguments: {op: "lock_preview", args}
      });
      const text = response.content[0].text;
      assert.ok(!response.isError, text);
      const result = JSON.parse(text);
      assert.equal(result.originalKept, marked + (!selected && merge ? incoming : 0));
      assert.equal(result.incomingKept, selected || merge ? 0 : incoming);
    }
  }
  console.log("8 live lock checks passed");
} finally {
  await client.close();
}
