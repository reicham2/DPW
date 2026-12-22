# ── Pinned dependency versions ───────────────────────────────────────────────
UWEBSOCKETS_VERSION := v20.78.0
USOCKETS_VERSION    := v0.8.8

# Dev-Compose-Datei (docker-compose.yml = Produktion mit GHCR-Images)
DC := docker compose -f docker-compose-dev.yml

.PHONY: up down build rebuild logs logs-backend logs-frontend logs-db \
       restart restart-backend restart-frontend restart-db \
	db-reset db-seed ps clean full-rebuild update-deps \
	build-prod rebuild-prod rebuild-backend-prod rebuild-frontend-prod \
	new-branch fresh test test-frontend test-backend test-schema test-api test-watch \
	generate-vapid-keys

# ── Shortcut-Targets ─────────────────────────────────────────────────────────
new-branch: clean fresh

fresh:
	$(DC) down -v --remove-orphans
	BACKEND_BUILD_TYPE=Debug ENABLE_DEBUG_AUTH=1 FRONTEND_ENABLE_DEBUG_AUTH=1 $(DC) up -d --build --force-recreate --wait
	$(DC) exec -T db psql -U activities_user -d activities < db/seed.sql
	@echo "✅ Frische Umgebung aufgebaut und Testdaten geladen"

# ── Tests (laufen im Container) ──────────────────────────────────────────────
test: test-frontend test-backend test-schema test-api

generate-vapid-keys:
	@node -e "const crypto=require('crypto'); const ecdh=crypto.createECDH('prime256v1'); ecdh.generateKeys(); const b64u=b=>b.toString('base64').replace(/\+/g,'-').replace(/\//g,'_').replace(/=+$$/,''); console.log('DPW_VAPID_PUBLIC_KEY=' + b64u(ecdh.getPublicKey())); console.log('DPW_VAPID_PRIVATE_KEY=' + b64u(ecdh.getPrivateKey())); console.log('DPW_VAPID_SUBJECT=mailto:admin@example.com');"

test-frontend:
	@echo "── Frontend Unit Tests ──────────────────────────────────────────"
	docker run --rm -w /app -v "$(CURDIR)/frontend:/app" node:22-alpine sh -c "npm ci --silent 2>/dev/null && npx vitest run --reporter=verbose"

test-backend:
	@echo "── Backend Unit Tests ───────────────────────────────────────────"
	docker build -f backend/Dockerfile.test backend/ -t dpw-test-backend -q && \
	docker run --rm dpw-test-backend

test-schema:
	@echo "── Schema-Upgrade Tests ─────────────────────────────────────────"
	sh scripts/schema-upgrade-tests.sh

test-api:
	@echo "── Backend API Integration Tests ───────────────────────────────"
	$(DC) down -v --remove-orphans
	BACKEND_BUILD_TYPE=Debug ENABLE_DEBUG_AUTH=1 FRONTEND_ENABLE_DEBUG_AUTH=1 $(DC) up -d --build --wait db redis backend frontend
	$(DC) exec -T db psql -U activities_user -d activities < db/seed.sql
	$(DC) exec -T db psql -v ON_ERROR_STOP=1 -U activities_user -d activities < scripts/api-auth-fixtures.sql
	$(DC) exec -T db psql -v ON_ERROR_STOP=1 -U activities_user -d activities < scripts/api-guest-edit-fixtures.sql
	$(DC) exec -T db psql -v ON_ERROR_STOP=1 -U activities_user -d activities < backend/tests/test_cron_notifications.sql
	$(DC) exec -T db psql -v ON_ERROR_STOP=1 -U activities_user -d activities < backend/tests/test_activity_reminders.sql
	docker run --rm --network host -v "$(CURDIR):/etc/newman" postman/newman:alpine \
		run /etc/newman/scripts/api-tests.postman_collection.json \
		--env-var baseUrl=http://127.0.0.1:8000/api --reporters cli
	docker run --rm --network host -v "$(CURDIR):/tests:ro" -w /tests node:22-alpine \
		node --test scripts/api-websocket-tests.mjs
	docker run --rm --network host -v "$(CURDIR):/tests:ro" -w /tests node:22-alpine \
		node --test scripts/api-reminder-tests.mjs
	docker run --rm --network host -v "$(CURDIR):/tests:ro" -w /tests node:22-alpine \
		node --test scripts/api-program-image-tests.mjs
	docker run --rm --network host -v "$(CURDIR):/tests:ro" -w /tests node:22-alpine \
		node --test scripts/api-guest-edit-tests.mjs
	docker run --rm --network host -v "$(CURDIR):/tests:ro" -w /tests node:22-alpine \
		node --test scripts/api-activity-import-tests.mjs
	docker run --rm --network host -v "$(CURDIR):/tests:ro" -w /tests node:22-alpine \
		node --test scripts/api-permission-tests.mjs
	docker run --rm --network host -v "$(CURDIR):/tests:ro" -w /tests node:22-alpine \
		node --test scripts/api-camp-tests.mjs
	docker run --rm --network host -v "$(CURDIR):/tests:ro" -w /tests node:22-alpine \
		node --test scripts/api-feature-tests.mjs

# ── Alles starten / stoppen ──────────────────────────────────────────────────
up:
	$(DC) up -d

down:
	$(DC) down

# ── Bauen (immer Debug + Debug-Auth) ─────────────────────────────────────────
build:
	BACKEND_BUILD_TYPE=Debug ENABLE_DEBUG_AUTH=1 FRONTEND_ENABLE_DEBUG_AUTH=1 $(DC) build

rebuild:
	BACKEND_BUILD_TYPE=Debug ENABLE_DEBUG_AUTH=1 FRONTEND_ENABLE_DEBUG_AUTH=1 $(DC) up -d --no-deps --build --force-recreate

rebuild-backend:
	BACKEND_BUILD_TYPE=Debug ENABLE_DEBUG_AUTH=1 $(DC) up -d --no-deps --build --force-recreate backend

rebuild-frontend:
	FRONTEND_ENABLE_DEBUG_AUTH=1 $(DC) up -d --no-deps --build --force-recreate frontend

# ── Bauen (Production: Release, kein Debug-Auth) ─────────────────────────────
build-prod:
	BACKEND_BUILD_TYPE=Release ENABLE_DEBUG_AUTH=0 FRONTEND_ENABLE_DEBUG_AUTH=0 $(DC) build

rebuild-prod:
	BACKEND_BUILD_TYPE=Release ENABLE_DEBUG_AUTH=0 FRONTEND_ENABLE_DEBUG_AUTH=0 $(DC) up -d --no-deps --build --force-recreate

rebuild-backend-prod:
	BACKEND_BUILD_TYPE=Release ENABLE_DEBUG_AUTH=0 $(DC) up -d --no-deps --build --force-recreate backend

rebuild-frontend-prod:
	FRONTEND_ENABLE_DEBUG_AUTH=0 $(DC) up -d --no-deps --build --force-recreate frontend

# ── Logs ─────────────────────────────────────────────────────────────────────
logs:
	$(DC) logs -f

logs-backend:
	$(DC) logs -f backend

logs-frontend:
	$(DC) logs -f frontend

logs-db:
	$(DC) logs -f db

# ── Neustart (ohne neu zu bauen) ─────────────────────────────────────────────
restart:
	$(DC) restart

restart-backend:
	$(DC) restart backend

restart-frontend:
	$(DC) restart frontend

restart-db:
	$(DC) restart db

# ── Datenbank ────────────────────────────────────────────────────────────────
db-reset:
	$(DC) down -v
	$(DC) up -d --wait
	@echo "✅ DB bereit (Schema aus init.sql geladen)"

db-seed: db-reset
	$(DC) exec -T db psql -U activities_user -d activities < db/seed.sql
	@echo "✅ Testdaten geladen"

db-shell:
	$(DC) exec db psql -U activities_user -d activities

# ── Status / Aufräumen ───────────────────────────────────────────────────────
ps:
	$(DC) ps

clean:
	$(DC) down -v --rmi local --remove-orphans

# ── Backend-Deps aktualisieren ───────────────────────────────────────────────
update-deps:
	rm -rf backend/deps/uWebSockets backend/deps/uSockets
	git -c advice.detachedHead=false clone --depth 1 --branch $(UWEBSOCKETS_VERSION) https://github.com/uNetworking/uWebSockets.git backend/deps/uWebSockets
	git -c advice.detachedHead=false clone --depth 1 --branch $(USOCKETS_VERSION) https://github.com/uNetworking/uSockets.git backend/deps/uSockets
	rm -rf backend/deps/uWebSockets/.git backend/deps/uSockets/.git
	@echo "✅ Deps aktualisiert (uWebSockets $(UWEBSOCKETS_VERSION), uSockets $(USOCKETS_VERSION))"

# ── Komplett-Rebuild (Cache löschen) ─────────────────────────────────────────
full-rebuild: update-deps
	docker builder prune --all -f
	$(DC) build --no-cache
	$(DC) up -d --force-recreate
	@echo "✅ Full rebuild abgeschlossen"
