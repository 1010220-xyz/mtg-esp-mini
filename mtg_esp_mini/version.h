#ifndef MINI_VERSION_H
#define MINI_VERSION_H
/* Shown on Setup > Device and in the serial log at start-up. A release
   is made by tagging v<this version> (see .github/workflows/release.yml). */
#define MINI_VERSION "0.1.0"

/* Where updates come from: GitHub Releases of this repo, mirrored on its
   GitHub Pages site (which phones can read too). Owner in lower case. */
#define MINI_REPO_OWNER "1010220-xyz"
#define MINI_REPO_NAME "mtg-esp-mini"
#define MINI_PAGES_URL "https://" MINI_REPO_OWNER ".github.io/" MINI_REPO_NAME "/"
#define MINI_RELEASES_URL "https://github.com/" MINI_REPO_OWNER "/" MINI_REPO_NAME "/releases/latest"
#endif
