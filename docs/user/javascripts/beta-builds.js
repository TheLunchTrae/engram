// Fills in the table of installer/beta-builds.md from the beta set's list,
// beta.json, which the Build workflow publishes beside the guide.
// docs/developer/installer.md describes the list. The script asks the guide's
// own site for it and no other site for anything.
(() => {
    const list = new URL("../beta.json", document.currentScript.src);
    const commits = "https://github.com/TheLunchTrae/engram/commit/";

    const element = (tag, text = "") => {
        const made = document.createElement(tag);
        made.textContent = text;
        return made;
    };

    // Reads the whole list or throws: a list with a part that cannot be shown
    // is shown not at all.
    const read = async () => {
        const response = await fetch(list, { cache: "no-cache" });
        if (!response.ok) throw new Error(`${list} answered ${response.status}`);
        const { commit, mods } = await response.json();
        const usable =
            /^[0-9a-f]{40}$/.test(commit) &&
            Array.isArray(mods) &&
            mods.every((mod) => typeof mod.id === "string" && typeof mod.version === "string" && mod.size > 0);
        if (!usable) throw new Error(`${list} is not a beta set's list`);
        return { commit, mods };
    };

    const fill = async () => {
        // The table is the first one after the heading, wherever the theme
        // has put it by now: it wraps a table in elements of its own.
        const heading = document.getElementById("the-current-builds");
        const table = [...(heading?.parentElement.querySelectorAll("table") ?? [])].find(
            (table) => heading.compareDocumentPosition(table) & Node.DOCUMENT_POSITION_FOLLOWING,
        );
        if (!table) return;
        table.setAttribute("aria-labelledby", heading.id);
        for (const cell of table.tHead.rows[0].cells) cell.scope = "col";

        // The status is in the page before it has text, so that a screen
        // reader announces the text when it comes.
        const status = element("p");
        status.setAttribute("role", "status");
        heading.after(status);

        try {
            const { commit, mods } = await read();
            const rows = mods.map((mod) => {
                const link = element("a");
                link.href = new URL(`beta/${commit}/${encodeURIComponent(mod.id)}.geode`, list);
                link.append(element("code", `${mod.id}.geode`));
                const name = element("th");
                name.scope = "row";
                name.append(link);
                const row = element("tr");
                row.append(name, element("td", mod.version), element("td", `${(mod.size / 1e6).toFixed(1)} MB`));
                return row;
            });
            const built = element("a", commit.slice(0, 7));
            built.href = commits + commit;
            table.tBodies[0].replaceChildren(...rows);
            status.replaceChildren("Built from commit ", built, ".");
        } catch {
            status.textContent = "The list of beta builds could not be read. Reload the page to try again.";
        }
    };

    // document$ is the theme's. It gives the page on the first load and again
    // after each instant navigation, which swaps the page in without loading
    // this script again.
    document$.subscribe(fill);
})();
