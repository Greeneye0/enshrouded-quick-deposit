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
} finally {
  await client.close();
}
