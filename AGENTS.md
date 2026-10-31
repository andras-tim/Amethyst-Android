# Amethyst::Dras - agent instructions

## Stay clean against upstream

This repo is a fork of [AngelAuraMC/Amethyst-Android](https://github.com/AngelAuraMC/Amethyst-Android). Validate every
change against the current upstream, not against the last known base:

```bash
git fetch upstream
git rev-list --count HEAD..upstream/v3_openjdk                   # how far behind
git merge-tree --write-tree --name-only HEAD upstream/v3_openjdk # trial merge, lists the conflicts
git diff --stat "$(git merge-base upstream/v3_openjdk HEAD)" HEAD
```

- Keep changes in upstream files small and new code in new files, so the next merge stays easy.
- Don't change upstream code without a need. No site or pack specific value in the APK.
- Texts of the fork go into `values/strings_dras.xml`, their Hungarian into `values-hu/strings_dras.xml`. The
  `values*/strings.xml` files stay as upstream and its Crowdin have them; a Hungarian text Crowdin lacks also goes into
  `values-hu/strings_dras.xml`. When a merge brings it from Crowdin, the build fails with "Duplicate resources": drop
  ours.
- Report the result with the change: commits behind, conflicting files, and what the change added to them.

## Give fixes back, follow upstream

- Every fix that is not specific to this fork (a crash, a renderer or driver workaround, a compatibility hook) is made
  so it can go upstream as it is: self-contained, in upstream style, no fork names or values in it. Offer the owner an
  upstream PR for it once it works on a device; open the PR only on the owner's yes.
- When upstream has moved on, rebase `dras` onto `upstream/v3_openjdk` (in a transient worktree, then a
  force-with-lease push on the owner's yes); a fork commit that upstream has taken over or replaced is dropped in the
  rebase. Check how far behind upstream is at the start of every round of work on this repo.

## The setup site describes this app

The setup site (`docs/` and `tools/site.py` of `andras-tim/mc-dras-modpack`) walks players through this app: its
screens and labels as a Hungarian phone shows them, the browser login icon, the profile editor fields and the APK
size. A change to any of them updates the site in the same round; the list of what the site repeats is in the infra
repo's `docker.mc-java` `DEVELOPMENT.md`.

## Releases

Release tags are `<upstream version>-dras.<n>` (e.g. `1.1.7-dras.7`): signed, annotated, with a bullet changelog in the
tag message, and a GitHub release taken from it. A release only when the user asks for it at the end of a round:
fixes collect on the branch, not one release per fix.
