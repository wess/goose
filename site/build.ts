import { cp, mkdir } from "node:fs/promises";
import { dirname, join, posix, resolve } from "node:path";

const root = resolve(import.meta.dir, "..");
const output = join(root, "build/site");
const version = (await Bun.file(join(root, "VERSION")).text()).trim();
const paths = [...new Bun.Glob("docs/**/*.md").scanSync({ cwd: root })].sort();
const published = new Set(paths);

const groups = [
  ["Package manager", [
    ["packagemanager/index", "Overview"],
    ["packagemanager/start", "Quickstart"],
    ["packagemanager/selfhost", "Build Goose with Goose"],
    ["packagemanager/commands", "Commands"],
    ["packagemanager/configuration", "Configuration"],
    ["packagemanager/dependencies", "Dependencies"],
    ["packagemanager/packages", "Author packages"],
    ["packagemanager/plugins", "Plugins"],
  ]],
  ["libgoose", [
    ["library/index", "Overview"],
    ["library/create", "Build a package manager"],
    ["library/start", "Quickstart"],
    ["library/framework", "Framework"],
    ["library/api", "API reference"],
    ["library/examples", "Examples"],
  ]],
  ["Nimp tutorial", [
    ["library/nimp/index", "Meet Nimp"],
    ["library/nimp/workspace", "Build a Node workspace"],
    ["library/nimp/build", "Build and extend Nimp"],
  ]],
] as const;

function escapeHtml(text: string) {
  return text.replaceAll("&", "&amp;").replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;").replaceAll('"', "&quot;");
}

function render(path: string, markdown: string) {
  const page = path.replace(/\.md$/, ".html");
  const folder = posix.dirname(path);
  const relative = (to: string) => posix.relative(folder, to);
  const asset = (file: string) => relative(file);
  const title = markdown.match(/^# (.+)/m)?.[1] ?? "Documentation";
  const body = Bun.markdown.html(markdown, { headings: { ids: true } })
    .replace(/href="([^"]+)"/g, (match, href: string) => {
      if (/^(?:[a-z]+:|\/|#)/i.test(href)) return match;
      const [target, fragment] = href.split("#", 2);
      const source = posix.normalize(posix.join(folder, target));
      const anchor = fragment ? "#" + fragment : "";
      if (published.has(source)) return 'href="' + relative(source.replace(/\.md$/, ".html")) + anchor + '"';
      const kind = target.endsWith("/") ? "tree" : "blob";
      return 'href="https://github.com/wess/goose/' + kind + '/main/' + escapeHtml(source) + anchor + '"';
    });

  const link = (slug: string, label: string) => {
    const target = "docs/" + slug + ".html";
    const current = target === page ? ' aria-current="page"' : "";
    return '<a href="' + relative(target) + '"' + current + '>' + label + '</a>';
  };
  const sidebar = link("index", "Documentation home") + groups.map(([heading, items]) =>
    "<p>" + heading + "</p>" + items.map(([slug, label]) => link(slug, label)).join("")).join("");

  return `<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta name="theme-color" content="#241b2a">
  <title>${escapeHtml(title)} · Goose</title>
  <link rel="icon" href="${asset("assets/goose.png")}">
  <link rel="stylesheet" href="${asset("styles.css")}">
</head>
<body>
  <header class="masthead">
    <nav class="nav wrap" aria-label="Main navigation">
      <a class="brand" href="${relative("index.html")}"><img src="${asset("assets/goose.png")}" alt="" width="29" height="29"> Goose</a>
      <div class="navlinks">
        <a href="${relative("index.html")}#install">Install</a>
        <a href="${relative("docs/index.html")}">Docs</a>
        <a class="source" href="https://github.com/wess/goose">GitHub <span aria-hidden="true">↗</span></a>
      </div>
    </nav>
  </header>
  <main class="wrap docs-layout">
    <nav class="docnav" aria-label="Documentation">${sidebar}</nav>
    <article class="article">${body}</article>
  </main>
  <footer class="footer">
    <div class="wrap">
      <a class="brand" href="${relative("index.html")}"><img src="${asset("assets/goose.png")}" alt="" width="23" height="23"> Goose</a>
      <a href="https://github.com/wess/goose/blob/main/${path}">Edit this page on GitHub</a>
    </div>
  </footer>
</body>
</html>`;
}

await mkdir(output, { recursive: true });
await Promise.all([
  cp(join(import.meta.dir, "assets"), join(output, "assets"), { recursive: true }),
  ...["app.js", "scene.js", "styles.css", "docs.html"].map((file) =>
    cp(join(import.meta.dir, file), join(output, file))),
  Bun.file(join(import.meta.dir, "index.html")).text().then((home) =>
    Bun.write(join(output, "index.html"), home.replaceAll("{{version}}", version))),
  ...paths.map(async (path) => {
    const target = join(output, path.replace(/\.md$/, ".html"));
    await mkdir(dirname(target), { recursive: true });
    await Bun.write(target, render(path, await Bun.file(join(root, path)).text()));
  }),
]);

console.log(`Built Goose v${version} site with ${paths.length} documentation pages`);
