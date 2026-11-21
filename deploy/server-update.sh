#!/bin/sh
# Runs ON THE SERVER (as root) and puts a new interface in place. deploy.bat uploads and starts it.
# It only touches the web folder and one line of the nginx site. Before each change it keeps a copy,
# and if nginx does not accept the new configuration the old one is put back.
set -eu

APP="${APP:-/opt/rental}"
WEB="$APP/web"
PACK="${PACK:-/tmp/rental-web.tgz}"
PORT="${PORT:-8090}"
NGINX_DIRS="${NGINX_DIRS:-/etc/nginx/sites-enabled /etc/nginx/conf.d}"
SITE="${SITE:-rental.raxel.uz}"
STAMP="$(date +%Y%m%d-%H%M%S)"

[ -d "$WEB" ] || { echo "There is no $WEB on this server. Nothing was changed."; exit 1; }
[ -f "$PACK" ] || { echo "The upload $PACK is missing. Nothing was changed."; exit 1; }

# 1. Keep the interface that is live now.
tar -czf "$APP/web-before-$STAMP.tgz" -C "$WEB" .
echo "Saved the current interface as $APP/web-before-$STAMP.tgz"

# 2. New files over the old ones, owned by whoever owns the folder.
OWNER="$(stat -c %U:%G "$WEB")"
tar -xzf "$PACK" -C "$WEB" --no-same-owner
chown -R "$OWNER" "$WEB"
chmod -R u+rX "$WEB"
echo "Copied the new interface into $WEB"

# 3. Fonts are local now, so the nginx site must allow them from this site.
OLD="style-src 'self' 'unsafe-inline' https://fonts.googleapis.com; font-src https://fonts.gstatic.com;"
NEW="style-src 'self' 'unsafe-inline'; font-src 'self';"
# Other sites on this server use the same policy line, so the file is found by this site's
# server_name first, and only then checked for the old line. Never search by the line alone.
CONF=""
for dir in $NGINX_DIRS; do
    [ -d "$dir" ] || continue
    for found in $(grep -RlE "server_name[^;]*[[:space:]]$SITE[[:space:];]" "$dir" 2>/dev/null || true); do
        if grep -qF "$OLD" "$found"; then CONF="$(readlink -f "$found")"; break 2; fi
    done
done

if [ -z "$CONF" ]; then
    echo "The nginx site already allows local fonts, or its policy line is written differently. nginx was left alone."
else
    cp -p "$CONF" "$APP/nginx-site-before-$STAMP.conf"
    sed -i "s#$OLD#$NEW#" "$CONF"
    if nginx -t >/dev/null 2>&1; then
        systemctl reload nginx
        echo "Updated $CONF and reloaded nginx"
    else
        cp -p "$APP/nginx-site-before-$STAMP.conf" "$CONF"
        echo "nginx did not accept the change, so $CONF was put back. The new fonts will be blocked until that line is fixed by hand."
    fi
fi

# 4. Is the new page being served?
if command -v curl >/dev/null 2>&1; then
    if curl -fsS "http://127.0.0.1:$PORT/" 2>/dev/null | grep -q 'auth-stage'; then
        echo "Check passed: the server answers with the new sign-in page."
    else
        echo "Check failed: port $PORT does not answer with the new page. Look at: systemctl status rental"
    fi
fi
rm -f "$PACK"
echo "Done."
