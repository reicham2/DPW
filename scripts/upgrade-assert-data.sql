DO $$
DECLARE
    fixture record;
    old_row jsonb;
    preserved boolean;
BEGIN
    IF (SELECT count(*) FROM upgrade_test.expected) <> 14 THEN
        RAISE EXCEPTION 'Baseline data oracle is missing or incomplete';
    END IF;
    FOR fixture IN SELECT * FROM upgrade_test.expected LOOP
        FOR old_row IN SELECT value FROM jsonb_array_elements(fixture.rows) LOOP
            -- Intentional transformation: schema sync grants the admin role every
            -- permission (asserted below), so only the role itself must survive.
            IF fixture.table_name = 'role_permissions' AND old_row->>'role' = 'admin' THEN
                old_row := jsonb_build_object('role', 'admin');
            END IF;
            -- New columns are allowed, but every existing value must survive.
            EXECUTE format('SELECT EXISTS (
                SELECT 1 FROM public.%I t WHERE (to_jsonb(t) - ''updated_at'') @> $1
            )', fixture.table_name) INTO preserved USING old_row;
            IF NOT preserved THEN
                RAISE EXCEPTION 'Upgrade lost or changed data in %: %', fixture.table_name, old_row;
            END IF;
        END LOOP;
    END LOOP;
END $$;

\if :upgraded
DO $$
BEGIN
    IF EXISTS (
        SELECT 1 FROM role_permissions p, jsonb_each(to_jsonb(p) - 'role') AS col(key, value)
        WHERE p.role = 'admin' AND value NOT IN ('"all"'::jsonb, 'true'::jsonb)
    ) THEN
        RAISE EXCEPTION 'Schema sync did not grant the admin role every permission';
    END IF;
END $$;
DO $$
BEGIN
    -- Legacy baselines lack these columns; assert their defaults after upgrading.
    IF EXISTS (
        SELECT 1 FROM upgrade_test.expected
        WHERE table_name = 'event_templates' AND NOT (rows->0 ? 'is_default')
    ) AND NOT EXISTS (
        SELECT 1 FROM event_templates WHERE id = '15500000-0000-0000-0000-000000000009'
          AND name = 'Standard' AND is_default
    ) THEN
        RAISE EXCEPTION 'Legacy Event template did not become the preserved department default';
    END IF;
END $$;
\endif
