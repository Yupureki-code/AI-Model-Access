# F3: Real Manual QA — Evidence Summary

## API Tests (curl) — 7/7 PASS

1. GET /api/sessions → 200, `[]` (empty array)
2. POST /api/sessions → 200, response contains `"id"` field
3. GET /api/sessions → 200, new session appears in list
4. GET /api/sessions/:id → 200, contains `model_name` and `messages` array
5. DELETE /api/sessions/:id → 200, `{"ok":true}`
6. GET /api/sessions/:id (deleted) → 404, `{"code":404,"error":"Session not found"}`
7. POST with invalid JSON → 400, `{"code":400,"error":"Invalid JSON body"}`

## Frontend Tests (Playwright) — 12/12 PASS

1. Page loads with title "AI Model Access" ✓
2. Sidebar visible with "Sessions" header ✓
3. "+ New" button visible ✓
4. Chat area visible ✓
5. Placeholder/empty state visible ✓
6. Input textarea visible ✓
7. Send button visible ✓
8. Click "+ New" → session appears in sidebar ✓
9. Click on session → chat area activates ✓
10. Type "Hello", click Send → message appears ✓
11. Screenshot saved: `.sisyphus/evidence/f3-frontend.png` ✓
12. User message bubble visible ✓

## Persistence Test — PASS

- Sessions listed before kill: `[{llama3.2, f5c5736e...}]`
- Server killed, restarted with same DB path
- Sessions after restart: `[{llama3.2, f5c5736e...}]` — identical
- Playwright verification: llama3.2 session visible in sidebar after restart

## VERDICT: APPROVE

All tests pass. The server handles CRUD operations correctly, serves the frontend, 
persists data across restarts, and properly handles error cases (404, 400).
