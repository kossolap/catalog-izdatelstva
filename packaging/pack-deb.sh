#!/bin/sh
set -eu

if [ "$#" -ne 2 ]; then
    echo "Использование: sh packaging/pack-deb.sh build/publisher-qt путь-к-пакету.deb" >&2
    exit 2
fi

binary=$1
output=$2
architecture=$(dpkg --print-architecture)
stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' 0
chmod 755 "$stage"
install -Dm755 "$binary" "$stage/usr/lib/catalog-izdatelstva/publisher-qt"
install -Dm755 "$(dirname "$0")/setup-postgres.sh" "$stage/usr/share/catalog-izdatelstva/setup-postgres.sh"
install -d "$stage/DEBIAN" "$stage/usr/bin" "$stage/usr/share/applications"

cat > "$stage/DEBIAN/control" <<EOF
Package: catalog-izdatelstva
Version: 1.2.0
Section: office
Priority: optional
Architecture: $architecture
Maintainer: Catalog Publisher <269203251+kossolap@users.noreply.github.com>
Depends: libc6 (>= 2.38), libstdc++6 (>= 13), libqt6widgets6t64, libqt6network6t64, libqt6sql6-psql, postgresql, qt6-qpa-plugins, qt6-translations-l10n
Description: Publishing catalog and print cost calculator
 Desktop application for maintaining a publishing catalog in PostgreSQL,
 calculating print costs and exporting budget lists.
EOF

cat > "$stage/usr/bin/publisher-qt" <<'EOF'
#!/bin/sh
set -eu
umask 077
workspace=${XDG_DATA_HOME:-"$HOME/.local/share"}/publisher/catalogs
mkdir -p "$workspace"
cd "$workspace"
exec /usr/lib/catalog-izdatelstva/publisher-qt "$@"
EOF
chmod 755 "$stage/usr/bin/publisher-qt"

cat > "$stage/usr/share/applications/catalog-izdatelstva.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=Каталог издательства
Comment=Каталог изданий и расчёт стоимости печати
Exec=publisher-qt
Icon=x-office-spreadsheet
Terminal=false
Categories=Office;
EOF

dpkg-deb --root-owner-group --build "$stage" "$output"

