-- DB user for the launcher API. Apply as root, with the password substituted (keep it out of git and shell history):
--   sed -e "s/CHANGE_ME/<password>/" -e "s/CHANGE_HOST/<subnet>/" sql/grants.sql | docker exec -i <ac-database container> mysql -uroot -p
-- <subnet> = the azerothcore-wotlk_ac-network subnet as a MySQL host pattern (e.g. 172.20.%), so the user cannot be used
-- from anywhere else; the tests substitute '%'.
-- Least privilege: column-level grants on acore_auth.account (the API never touches session_key, totp_secret,
-- locked (AC's IP lock, enforced by the authserver; the launcher ignores it), ... and cannot rewrite them). One SELECT line per characters database (one per realm) at the bottom.
-- The API creates and migrates acore_launcher itself at startup (never through AzerothCore's data/sql/updates).

CREATE DATABASE IF NOT EXISTS `acore_launcher` DEFAULT CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;

CREATE USER IF NOT EXISTS 'launcher'@'CHANGE_HOST' IDENTIFIED BY 'CHANGE_ME';
ALTER USER 'launcher'@'CHANGE_HOST' IDENTIFIED BY 'CHANGE_ME';

GRANT SELECT (id, username, salt, verifier, joindate, last_login) ON `acore_auth`.`account` TO 'launcher'@'CHANGE_HOST';
GRANT INSERT (username, salt, verifier, expansion, reg_mail, email, joindate) ON `acore_auth`.`account` TO 'launcher'@'CHANGE_HOST';
GRANT UPDATE (salt, verifier) ON `acore_auth`.`account` TO 'launcher'@'CHANGE_HOST';
GRANT SELECT ON `acore_auth`.`account_banned` TO 'launcher'@'CHANGE_HOST';
GRANT SELECT ON `acore_auth`.`realmlist` TO 'launcher'@'CHANGE_HOST';
GRANT INSERT ON `acore_auth`.`realmcharacters` TO 'launcher'@'CHANGE_HOST';
GRANT ALL PRIVILEGES ON `acore_launcher`.* TO 'launcher'@'CHANGE_HOST';

-- Online count for /api/status: one line per realm characters database (and the same list in CHAR_DB).
GRANT SELECT (account, online) ON `acore_characters`.`characters` TO 'launcher'@'CHANGE_HOST';
-- GRANT SELECT (account, online) ON `acore_characters_freepick`.`characters` TO 'launcher'@'CHANGE_HOST';

FLUSH PRIVILEGES;
