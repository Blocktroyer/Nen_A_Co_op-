-- Nen: each player's flowers, kept on the server so the partner's game can read them
-- (the sobbing stone asks for a flower from the other side of the mountain).
-- Run once in the Supabase dashboard -> SQL Editor. Safe to run again.
--
-- data holds lists of flowers, each {"id": "Tulip", "color": "Red", ...}:
--   inventory  picked and still held          received  arrived in letters, still held
--   unpicked   growing in the level, not picked yet
--   sent       sent away in letters            planted   put in a planter

create table if not exists public.flower_state (
  player_id  uuid primary key references auth.users(id) on delete cascade,
  data       jsonb not null default '{}'::jsonb,
  updated_at timestamptz not null default now(),
  constraint flower_state_size check (pg_column_size(data) <= 262144)
);

alter table public.flower_state enable row level security;

-- Players read only their own row directly; the partner's comes through get_partner_flower_state
drop policy if exists flower_state_read_own on public.flower_state;
create policy flower_state_read_own on public.flower_state
  for select to authenticated using (player_id = auth.uid());

-- Replace my flowers with the game's current lists
create or replace function public.save_flower_state(p_data jsonb)
returns void
language sql security definer set search_path = '' as $$
  insert into public.flower_state (player_id, data, updated_at)
  select auth.uid(), coalesce(p_data, '{}'::jsonb), now()
   where auth.uid() is not null
  on conflict (player_id) do update set data = excluded.data, updated_at = now()
$$;

-- My partner's flowers: null until they're paired and have played once.
-- Finds the partner as the other player id in my row of couples (whatever its columns are called).
create or replace function public.get_partner_flower_state()
returns jsonb
language sql stable security definer set search_path = '' as $$
  select f.data
    from public.couples c
    cross join lateral (select to_jsonb(c) as j) row_json
    join public.flower_state f
      on f.player_id <> auth.uid()
     and exists (select 1 from jsonb_each_text(row_json.j) e where e.value = f.player_id::text)
   where exists (select 1 from jsonb_each_text(row_json.j) e where e.value = auth.uid()::text)
   limit 1
$$;

revoke execute on function public.save_flower_state(jsonb) from public, anon;
grant execute on function public.save_flower_state(jsonb) to authenticated;
revoke execute on function public.get_partner_flower_state() from public, anon;
grant execute on function public.get_partner_flower_state() to authenticated;
