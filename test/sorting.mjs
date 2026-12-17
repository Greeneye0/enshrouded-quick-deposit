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
  // Same inventory as a real refill, but with isolated chest snapshots. Check
  // both the native refill exclusion and the individual move destination.
  let checked = 0;
  async function route(customIni, index, custom, extra = {}) {
    const args = { itemId: 779558916, name0: "Plants", held0: 779558916, partial0: true,
      name1: "Gardening", customIni, ...extra };
    const response = await client.callTool({
      name: "enshrouded_call", arguments: {op: "sort_preview", args}
    });
    const text = response.content[0].text;
    assert.ok(!response.isError, text);
    const result = JSON.parse(text);
    assert.equal(result.index, index, text);
    assert.equal(result.reason === "custom category", custom, text);
    assert.equal(result.bypassFirstRefill, custom, text);
    ++checked;
  }
  const header = "[CustomCategories]\n";
  const rose = header + "Gardening=Climbing Rose";
  for (const preference of [0, 1, 2]) {
    await route(rose, 1, true, {preference});
    await route(header + "; Gardening=Climbing Rose", 0, false, {preference});
    await route(header + "Gardening=Wig Head,Fur Rug", 1, true,
      {preference, itemId: 33917198, held0: 33917198, name0: "Furniture"});
  }
  await route(header + "Gardening=@BuildTools", 1, true);
  await route(header + "Other=@BuildTools\n gardening = , climbing ROSE , \nOther=Climbing Rose",
    1, true, {name2:"Other"});
  await route(header + "Gardening=Material_T2_Overgrowth_ClimbingRose", 1, true);
  await route(rose, 0, false, {name1:"Gardening Supplies"});
  await route(rose, 0, false, {full1:true, held1:779558916});
  await route(rose, 2, true, {full1:true, held1:779558916, name2:"Gardening"});
  await route(rose, 1, true, {full1:true, partial1:true, held1:779558916, name2:"Gardening"});
  await route(rose, 2, true, {partial2:true, held2:779558916, name2:"Gardening"});
  await route(header + "Gardening=Rose", 0, false);
  await route(header + "[QuickDeposit]\nGardening=Climbing Rose", 0, false);
  await route(header + "Gärten=Climbing Rose", 1, true, {name1:"GÄRTEN"});
  console.log(`${checked} custom routing and refill checks passed`);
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
