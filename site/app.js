const installer = document.querySelector("[data-install]");

if (installer) {
  const methods = [...installer.querySelectorAll("[data-method]")];
  const panels = [...installer.querySelectorAll("[data-panel]")];
  const copy = installer.querySelector("[data-copy]");
  let reset;

  for (const button of methods) {
    button.addEventListener("click", () => {
      for (const method of methods) method.setAttribute("aria-pressed", String(method === button));
      for (const panel of panels) panel.hidden = panel.dataset.panel !== button.dataset.method;
    });
  }

  copy.addEventListener("click", async () => {
    const active = panels.find((panel) => !panel.hidden);
    try {
      await navigator.clipboard.writeText(active.textContent.trim());
      copy.textContent = "Copied";
    } catch {
      const range = document.createRange();
      range.selectNodeContents(active);
      window.getSelection().removeAllRanges();
      window.getSelection().addRange(range);
      copy.textContent = "Selected";
    }
    clearTimeout(reset);
    reset = setTimeout(() => { copy.textContent = "Copy"; }, 1800);
  });
}
