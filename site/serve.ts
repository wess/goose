import { resolve } from "node:path";

await import("./build");
const root = resolve(import.meta.dir, "../build/site");
const port = Number(process.env.PORT ?? 4321);

Bun.serve({
  hostname: "127.0.0.1",
  port,
  async fetch(request) {
    const pathname = new URL(request.url).pathname;
    const path = resolve(root, "." + pathname + (pathname.endsWith("/") ? "index.html" : ""));
    if (!path.startsWith(root + "/")) return new Response("Not found", { status: 404 });
    const file = Bun.file(path);
    if (await file.exists()) return new Response(file);
    return new Response("Not found", { status: 404 });
  },
});

console.log(`Goose site at http://127.0.0.1:${port}`);
