#!/bin/sh
set -eu

if [ "$#" -ne 0 ] || [ "$(id -u)" -eq 0 ]; then
    echo "Запустите эту команду от своего пользователя Ubuntu, без sudo в начале." >&2
    exit 2
fi

role=$(id -un)
sudo -u postgres psql -X -v ON_ERROR_STOP=1 -v "app_role=$role" -d postgres <<'SQL'
SELECT format('CREATE ROLE %I LOGIN', :'app_role')
WHERE NOT EXISTS (SELECT FROM pg_catalog.pg_roles WHERE rolname = :'app_role')
\gexec

SELECT NOT EXISTS (
    SELECT FROM pg_catalog.pg_roles
    WHERE rolname = :'app_role' AND rolcanlogin AND NOT rolsuper
        AND NOT rolcreatedb AND NOT rolcreaterole AND NOT rolreplication AND NOT rolbypassrls
) AS unsuitable_role
\gset
\if :unsuitable_role
    \echo Для приложения нужна обычная роль PostgreSQL с именем пользователя Ubuntu.
    SELECT 1 / 0;
\endif

SELECT 'CREATE DATABASE publisher_catalog'
WHERE NOT EXISTS (SELECT FROM pg_catalog.pg_database WHERE datname = 'publisher_catalog')
\gexec
SELECT datdba <> (SELECT oid FROM pg_catalog.pg_roles WHERE rolname = current_user)
       AS unexpected_owner
FROM pg_catalog.pg_database WHERE datname = 'publisher_catalog'
\gset
\if :unexpected_owner
    \echo База publisher_catalog уже существует и принадлежит другому пользователю.
    SELECT 1 / 0;
\endif

\connect publisher_catalog
BEGIN;
REVOKE CONNECT, TEMPORARY ON DATABASE publisher_catalog FROM PUBLIC;
GRANT CONNECT ON DATABASE publisher_catalog TO :"app_role";

CREATE SCHEMA IF NOT EXISTS publisher;
REVOKE ALL ON SCHEMA publisher FROM PUBLIC;
GRANT USAGE ON SCHEMA publisher TO :"app_role";

CREATE TABLE IF NOT EXISTS publisher.catalogs (
    id integer GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    name text NOT NULL UNIQUE CHECK (octet_length(name) BETWEEN 1 AND 120 AND btrim(name) <> '')
);

CREATE TABLE IF NOT EXISTS publisher.editions (
    catalog_id integer NOT NULL REFERENCES publisher.catalogs(id),
    code integer NOT NULL CHECK (code > 0),
    title text NOT NULL CHECK (octet_length(title) BETWEEN 1 AND 4096),
    author text NOT NULL CHECK (octet_length(author) BETWEEN 1 AND 4096),
    mono_pages integer NOT NULL CHECK (mono_pages >= 0),
    color_pages integer NOT NULL CHECK (color_pages >= 0),
    print_run integer NOT NULL CHECK (print_run > 0),
    PRIMARY KEY (catalog_id, code),
    CHECK (mono_pages > 0 OR color_pages > 0)
);

GRANT SELECT, INSERT ON publisher.catalogs TO :"app_role";
GRANT SELECT, INSERT, UPDATE, DELETE ON publisher.editions TO :"app_role";
COMMIT;
SQL
