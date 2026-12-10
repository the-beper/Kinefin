#!/bin/sh
# Some ubuntu-26.04 runners start with an empty ubuntu.sources, so apt sees no Ubuntu archive (actions/runner-images#15501): run before `apt-get update`, it writes the stock sources when the file is empty
set -eu

sources=/etc/apt/sources.list.d/ubuntu.sources
[ -s "$sources" ] && exit 0
echo "::warning::empty $sources, writing the Ubuntu archive sources"
codename=$(. /etc/os-release && echo "$VERSION_CODENAME")
printf '%s\n' \
    'Types: deb' \
    'URIs: http://archive.ubuntu.com/ubuntu' \
    "Suites: $codename $codename-updates $codename-backports" \
    'Components: main restricted universe multiverse' \
    'Signed-By: /usr/share/keyrings/ubuntu-archive-keyring.gpg' \
    '' \
    'Types: deb' \
    'URIs: http://security.ubuntu.com/ubuntu' \
    "Suites: $codename-security" \
    'Components: main restricted universe multiverse' \
    'Signed-By: /usr/share/keyrings/ubuntu-archive-keyring.gpg' |
    sudo tee "$sources" >/dev/null
