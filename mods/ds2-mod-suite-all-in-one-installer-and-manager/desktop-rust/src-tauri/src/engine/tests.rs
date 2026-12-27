use super::*;
use tempfile::TempDir;

fn fixture() -> (TempDir, Engine) {
    let temp = tempfile::tempdir().unwrap();
    let mut e = Engine::new();
    e.package = temp.path().join("package");
    e.settings_dir = temp.path().join("profile");
    let game = temp.path().join("game");
    fs::create_dir_all(&game).unwrap();
    fs::write(game.join("DS2.exe"), b"test-game").unwrap();
    e.data.catalog.game.supported_versions[0].sha256 = hash(b"test-game");
    e.game = Some(game.clone());
    e.supported = true;
    for m in &mut e.data.catalog.mods {
        for f in &mut m.files {
            if f.kind != "config" {
                let raw = format!("test-payload:{}:{}", m.id, f.target).into_bytes();
                f.sha256 = hash(&raw);
                let p = e.package.join(&f.payload);
                fs::create_dir_all(p.parent().unwrap()).unwrap();
                fs::write(p, raw).unwrap();
            }
        }
    }
    let l = &mut e.data.catalog.loader;
    l.sha256 = hash(b"test-loader");
    l.known_compatible_hashes = vec![l.sha256.clone()];
    let p = e.package.join(&l.payload);
    fs::create_dir_all(p.parent().unwrap()).unwrap();
    fs::write(p, b"test-loader").unwrap();
    e.snapshot = Some(e.scan(&game).unwrap());
    (temp, e)
}
fn chosen(e: &Engine) -> Vec<String> {
    let mut groups = BTreeSet::new();
    e.data
        .catalog
        .mods
        .iter()
        .filter(|m| {
            m.exclusive_group
                .as_ref()
                .is_none_or(|g| groups.insert(g.clone()))
        })
        .map(|m| m.id.clone())
        .collect()
}

#[test]
#[ignore = "requires an extracted release in DS2_NEW_PACKAGE and a supported DS2_TEST_GAME_EXE"]
fn complete_release_installs_on_a_clean_game_and_switches_variants() {
    let temp = tempfile::tempdir().unwrap();
    let game = temp.path().join("game");
    fs::create_dir(&game).unwrap();
    let mut engine = Engine::new();
    engine.package = PathBuf::from(std::env::var_os("DS2_NEW_PACKAGE").unwrap());
    engine.settings_dir = temp.path().join("profile");
    let exe = game.join(&engine.data.catalog.game.executable);
    fs::copy(std::env::var_os("DS2_TEST_GAME_EXE").unwrap(), &exe).unwrap();
    let game_hash = hash_file(&exe).unwrap();
    engine.verify_package().unwrap();
    let initial = engine.inspect(Some(game.clone())).unwrap();
    assert!(initial.supported && initial.payload_ready && initial.installed.is_empty());
    let empty = engine.scan(&game).unwrap().hashes;
    let primary = chosen(&engine);
    let alternate: Vec<_> = engine
        .data
        .catalog
        .mods
        .iter()
        .filter(|m| m.exclusive_group.is_none() || !primary.contains(&m.id))
        .map(|m| m.id.clone())
        .collect();
    let components: BTreeSet<_> = primary.iter().chain(&alternate).collect();
    assert_eq!(components.len(), engine.data.catalog.mods.len());
    let setting = engine
        .data
        .fields
        .iter()
        .find(|f| f.mod_id == "climbing-power-gloves-range" && f.key == "Level1RangeMeters")
        .unwrap()
        .id
        .clone();
    let mut values = initial.values;
    values.insert(setting.clone(), "12".into());
    let mut first_install = None;
    // Restore the first clean install, then install again and switch all variant groups.
    for (index, selection) in [&primary, &primary, &alternate].into_iter().enumerate() {
        let plan = engine.preview(selection.clone(), values.clone()).unwrap();
        engine.apply(&plan.token).unwrap();
        let installed = engine.inspect(Some(game.clone())).unwrap();
        let ids: BTreeSet<_> = installed.installed.into_iter().collect();
        assert_eq!(ids, selection.iter().cloned().collect());
        assert_eq!(installed.values[&setting], "12");
        let state = engine.scan(&game).unwrap().hashes;
        let loader = &engine.data.catalog.loader;
        assert_eq!(state[&loader.file_name].as_ref(), Some(&loader.sha256));
        for m in engine
            .data
            .catalog
            .mods
            .iter()
            .filter(|m| ids.contains(&m.id))
        {
            for f in &m.files {
                if f.kind == "config" {
                    assert!(state[&f.target].is_some(), "{}", f.target);
                } else {
                    assert_eq!(state[&f.target].as_ref(), Some(&f.sha256), "{}", f.target);
                }
            }
        }
        let repeated = engine
            .preview(selection.clone(), installed.values.clone())
            .unwrap();
        assert!(
            repeated.changes.is_empty(),
            "Unexpected repeat changes for selection {index}"
        );
        values = installed.values;
        if index == 0 {
            engine.restore_latest().unwrap();
            assert_eq!(engine.scan(&game).unwrap().hashes, empty);
            engine.inspect(Some(game.clone())).unwrap();
        } else if index == 1 {
            first_install = Some(state);
        }
    }
    engine.restore_latest().unwrap();
    assert_eq!(engine.scan(&game).unwrap().hashes, first_install.unwrap());
    assert_eq!(hash_file(&exe).unwrap(), game_hash);
}

#[test]
#[ignore = "requires DS2_PREVIOUS_PAYLOAD and DS2_CFG_BUILDS"]
fn corrected_builds_upgrade_individually_and_restore_the_original_files() {
    let old_root = PathBuf::from(std::env::var_os("DS2_PREVIOUS_PAYLOAD").unwrap());
    let new_root = PathBuf::from(std::env::var_os("DS2_CFG_BUILDS").unwrap());
    let mut checked = 0;
    for m in Data::load().catalog.mods {
        let binary = m.files.iter().find(|f| f.kind == "binary").unwrap();
        let new = new_root.join(&m.id).join(&binary.target);
        if !new.is_file() {
            continue;
        }
        let old = old_root.join(&binary.payload);
        let old_hash = hash_file(&old).unwrap();
        assert_ne!(old_hash, binary.sha256, "{}", m.id);
        assert!(binary.previous_hashes.contains(&old_hash), "{}", m.id);
        assert_eq!(hash_file(&new).unwrap(), binary.sha256, "{}", m.id);

        let (_temp, mut e) = fixture();
        let game = e.game.clone().unwrap();
        let entry = e
            .data
            .catalog
            .mods
            .iter_mut()
            .find(|item| item.id == m.id)
            .unwrap();
        let file = entry.files.iter_mut().find(|f| f.kind == "binary").unwrap();
        file.sha256 = binary.sha256.clone();
        fs::copy(new, e.package.join(&file.payload)).unwrap();
        fs::copy(old, game.join(&file.target)).unwrap();
        let config = m.files.iter().find(|f| f.kind == "config");
        let original_ini = config.map(|f| {
            let mut bytes = fs::read(old_root.join(&f.payload)).unwrap();
            bytes.extend_from_slice(b"\r\n[Personal]\r\nNote=preserve\r\n");
            fs::write(game.join(&f.target), &bytes).unwrap();
            bytes
        });

        let view = e.inspect(Some(game.clone())).unwrap();
        assert!(view.installed.contains(&m.id), "{}", m.id);
        let plan = e.preview(vec![m.id.clone()], view.values).unwrap();
        e.apply(&plan.token).unwrap();
        assert_eq!(
            hash_file(&game.join(&binary.target)).unwrap(),
            binary.sha256
        );
        if let Some(f) = config {
            let text = fs::read_to_string(game.join(&f.target)).unwrap();
            assert!(text.contains("Note=preserve"), "{}", m.id);
        }
        e.restore_latest().unwrap();
        assert_eq!(hash_file(&game.join(&binary.target)).unwrap(), old_hash);
        if let (Some(f), Some(original)) = (config, original_ini) {
            assert_eq!(
                fs::read(game.join(&f.target)).unwrap(),
                original,
                "{}",
                m.id
            );
        }
        checked += 1;
    }
    assert_eq!(checked, 13);
}

#[test]
fn all_defaults_are_valid_and_complete() {
    let data = Data::load();
    assert_eq!(data.fields.len(), 418);
    assert_eq!(data.templates.len(), 27);
    assert_eq!(data.catalog.mods.len(), 34);
    data.validate_values(&data.defaults()).unwrap();
    let limit = data
        .fields
        .iter()
        .find(|f| f.key == "MaxCargoItems")
        .unwrap();
    for value in ["0", "160", "303", "480"] {
        assert_eq!(limit.normalize(value).unwrap(), value);
    }
    for value in ["-1", "1", "159", "481", "160.5"] {
        assert!(limit.normalize(value).is_err());
    }
}
#[test]
fn diagnostic_settings_default_off_and_preserve_an_explicit_opt_in() {
    let (_temp, mut e) = fixture();
    let game = e.game.clone().unwrap();
    let flags: Vec<_> = e
        .data
        .fields
        .iter()
        .filter(|f| f.key == "DebugLog")
        .cloned()
        .collect();
    let defaults = e.data.defaults();
    for field in &flags {
        assert_eq!(defaults[&field.id], "0", "{}", field.id);
    }
    let stats = flags
        .iter()
        .find(|f| f.mod_id == "sam-stats-booster")
        .unwrap();
    let selection = vec![stats.mod_id.clone()];
    let plan = e.preview(selection.clone(), defaults).unwrap();
    e.apply(&plan.token).unwrap();
    let ini = game.join(&stats.target);
    let installed = fs::read_to_string(&ini).unwrap();
    assert_eq!(Ini::parse(&installed).get(stats).as_deref(), Some("0"));

    let opted_in = installed.replace("DebugLog=0", "DebugLog=1");
    fs::write(&ini, &opted_in).unwrap();
    let view = e.inspect(Some(game)).unwrap();
    assert_eq!(view.values[&stats.id], "1");
    let mut with_extra = selection;
    with_extra.push("all-containers-small".into());
    let plan = e.preview(with_extra, view.values).unwrap();
    e.apply(&plan.token).unwrap();
    assert_eq!(fs::read_to_string(&ini).unwrap(), opted_in);
    e.restore_latest().unwrap();
    assert_eq!(fs::read_to_string(ini).unwrap(), opted_in);
}

#[test]
fn invalid_values_and_relationships_fail() {
    let data = Data::load();
    let mut v = data.defaults();
    let f = data.fields.iter().find(|f| f.kind == "decimal").unwrap();
    v.insert(f.id.clone(), "NaN".into());
    assert!(data.validate_values(&v).is_err());
    v = data.defaults();
    v.pop_first();
    assert!(data.validate_values(&v).is_err());
    v = data.defaults();
    let f = data
        .fields
        .iter()
        .find(|f| f.section == "HillAssist" && f.key == "FullAssistSlopeDegrees")
        .unwrap();
    v.insert(f.id.clone(), "1".into());
    assert!(data.validate_values(&v).is_err());
}
#[test]
fn uint64_preserves_exact_large_values() {
    let mut f = Data::load().fields[0].clone();
    f.kind = "uint64".into();
    f.min = None;
    f.max = None;
    f.multiple_of = None;
    assert_eq!(
        f.normalize("18446744073709551615").unwrap(),
        "18446744073709551615"
    );
    assert!(f.normalize("18446744073709551616").is_err());
    assert!(f.normalize("-1").is_err());
}
#[test]
fn dependencies_and_exclusivity() {
    let data = Data::load();
    let add = data
        .catalog
        .mods
        .iter()
        .find(|m| !m.requires.is_empty())
        .unwrap();
    let selected = data.selected(&[add.id.clone()]).unwrap();
    for dep in &add.requires {
        assert!(selected.contains(dep));
    }
    let m = data
        .catalog
        .mods
        .iter()
        .find(|m| m.exclusive_group.is_some())
        .unwrap();
    let group = m.exclusive_group.clone();
    let ids: Vec<_> = data
        .catalog
        .mods
        .iter()
        .filter(|m| m.exclusive_group == group)
        .map(|m| m.id.clone())
        .collect();
    assert!(data.selected(&ids).is_err());
    assert!(data.selected(&["unknown".into()]).is_err());
}
#[test]
fn ini_preserves_comments_unknown_keys_and_migrates_aliases() {
    let data = Data::load();
    let f = data.fields.iter().find(|f| !f.aliases.is_empty()).unwrap();
    let source=format!("; personal configuration\r\n[{}]\r\n{}=123 ; preserve this comment\r\n{}=222\r\nPersonalKey=56789\r\n\r\n[StoryData]\r\nCustomCoffin=987654321012345\r\n",f.section,f.aliases[0],f.key);
    let mut ini = Ini::parse(&source);
    ini.set(f, "150");
    let out = ini.render();
    assert!(out.contains("; personal configuration\r\n"));
    assert!(out.contains("; preserve this comment"));
    assert!(out.contains("PersonalKey=56789"));
    assert!(out.contains("CustomCoffin=987654321012345"));
    assert!(!out.contains(&format!("{}=", f.aliases[0])));
    assert_eq!(Ini::parse(&out).get(f).unwrap(), "150");
    assert_eq!(out.matches(&format!("{}=", f.key)).count(), 1);
}
#[test]
fn all_components_install_remove_and_restore() {
    let (_temp, mut e) = fixture();
    let ids = chosen(&e);
    let plan = e.preview(ids, e.data.defaults()).unwrap();
    assert!(plan.changes.len() > 45);
    e.apply(&plan.token).unwrap();
    let game = e.game.clone().unwrap();
    for m in &e.data.catalog.mods {
        if plan.selected.contains(&m.id) {
            for f in &m.files {
                assert!(game.join(&f.target).is_file(), "{}", f.target);
            }
        }
    }
    e.snapshot = Some(e.scan(&game).unwrap());
    let remove = e.preview(Vec::new(), e.data.defaults()).unwrap();
    e.apply(&remove.token).unwrap();
    assert!(game.join(&e.data.catalog.loader.file_name).exists());
    for m in &e.data.catalog.mods {
        for f in &m.files {
            if f.kind != "config" {
                assert!(!game.join(&f.target).exists());
            }
        }
    }
    e.restore_latest().unwrap();
    for m in &e.data.catalog.mods {
        if plan.selected.contains(&m.id) {
            for f in &m.files {
                assert!(game.join(&f.target).exists());
            }
        }
    }
}
#[test]
#[cfg(windows)]
fn readonly_backup_lock_blocks_installation_before_mod_writes() {
    let (_temp, mut e) = fixture();
    let game = e.game.clone().unwrap();
    let before = e.scan(&game).unwrap().hashes;
    let plan = e.preview(chosen(&e), e.data.defaults()).unwrap();
    let backup = game.join("DS2SuiteBackups");
    fs::create_dir(&backup).unwrap();
    let lock = backup.join("manager.lock");
    fs::write(&lock, b"").unwrap();
    let original = fs::metadata(&lock).unwrap().permissions();
    let mut readonly = original.clone();
    readonly.set_readonly(true);
    fs::set_permissions(&lock, readonly).unwrap();
    let result = e.apply(&plan.token);
    fs::set_permissions(&lock, original).unwrap();
    assert_eq!(
        result.unwrap_err(),
        "Write access to the game backup folder is required."
    );
    assert_eq!(e.scan(&game).unwrap().hashes, before);
    assert!(e.latest_journal(&game).unwrap().is_none());
}

#[test]
fn profile_write_failure_reports_completed_installation() {
    let (_temp, mut e) = fixture();
    let game = e.game.clone().unwrap();
    let m = e.data.catalog.mods[0].clone();
    let binary = m.files.iter().find(|f| f.kind != "config").unwrap();
    let plan = e.preview(vec![m.id.clone()], e.data.defaults()).unwrap();
    fs::write(&e.settings_dir, b"existing file").unwrap();
    let message = e.apply(&plan.token).unwrap();
    assert!(
        message.contains("settings profile could not be saved"),
        "{message}"
    );
    assert_eq!(
        hash_file(&game.join(&binary.target)).unwrap(),
        binary.sha256
    );
    assert_eq!(fs::read(game.join("DS2.exe")).unwrap(), b"test-game");
    assert!(e.inspect(Some(game)).unwrap().installed.contains(&m.id));
}

#[test]
fn payload_tamper_blocks_before_game_writes() {
    let (_temp, mut e) = fixture();
    let m = e.data.catalog.mods[0].clone();
    let f = m.files.iter().find(|f| f.kind != "config").unwrap();
    fs::write(e.package.join(&f.payload), b"modified").unwrap();
    assert!(e.preview(vec![m.id], e.data.defaults()).is_err());
    assert_eq!(fs::read_dir(e.game.as_ref().unwrap()).unwrap().count(), 1);
}
#[test]
fn unknown_existing_binary_is_never_overwritten() {
    let (_temp, mut e) = fixture();
    let m = e.data.catalog.mods[0].clone();
    let f = m.files.iter().find(|f| f.kind != "config").unwrap();
    let game = e.game.clone().unwrap();
    fs::write(game.join(&f.target), b"third-party build").unwrap();
    e.snapshot = Some(e.scan(&game).unwrap());
    assert!(e.preview(vec![m.id], e.data.defaults()).is_err());
    let plan = e.preview(Vec::new(), e.data.defaults()).unwrap();
    assert!(plan.changes.is_empty());
    assert_eq!(
        fs::read(game.join(&f.target)).unwrap(),
        b"third-party build"
    );
}
#[test]
fn stale_plan_does_not_overwrite_external_edit() {
    let (_temp, mut e) = fixture();
    let plan = e
        .preview(vec![e.data.catalog.mods[0].id.clone()], e.data.defaults())
        .unwrap();
    let c = e.plan.as_ref().unwrap().changes[0].clone();
    let game = e.game.clone().unwrap();
    fs::write(game.join(&c.name), b"external edit").unwrap();
    assert!(e.apply(&plan.token).is_err());
    assert_eq!(fs::read(game.join(&c.name)).unwrap(), b"external edit");
}
#[test]
fn interrupted_installation_rolls_back() {
    let (_temp, mut e) = fixture();
    e.preview(chosen(&e), e.data.defaults()).unwrap();
    let plan = e.plan.clone().unwrap();
    let game = e.game.clone().unwrap();
    let result = e.commit(&game, &plan.changes, &plan.expected, Some(3));
    assert!(result.unwrap_err().contains("rolled-back"));
    for c in &plan.changes {
        assert_eq!(read(&game.join(&c.name)).unwrap(), c.before);
    }
    assert!(e.latest_journal(&game).unwrap().is_none());
}
#[test]
fn backup_restore_rejects_modified_files() {
    let (_temp, mut e) = fixture();
    let p = e
        .preview(vec![e.data.catalog.mods[0].id.clone()], e.data.defaults())
        .unwrap();
    let name = e.plan.as_ref().unwrap().changes[0].name.clone();
    e.apply(&p.token).unwrap();
    fs::write(e.game.as_ref().unwrap().join(&name), b"later user edit").unwrap();
    assert!(e.restore_latest().is_err());
    assert_eq!(
        fs::read(e.game.as_ref().unwrap().join(name)).unwrap(),
        b"later user edit"
    );
}
#[test]
fn old_binary_updates_preserve_personal_ini() {
    let (_temp, mut e) = fixture();
    let m = e.data.catalog.mods[0].clone();
    let binary = m.files.iter().find(|f| f.kind != "config").unwrap();
    let ini = m.files.iter().find(|f| f.kind == "config").unwrap();
    let old = b"old-supported-build";
    e.data.catalog.mods[0]
        .files
        .iter_mut()
        .find(|f| f.target == binary.target)
        .unwrap()
        .previous_hashes
        .push(hash(old));
    let game = e.game.clone().unwrap();
    fs::write(game.join(&binary.target), old).unwrap();
    let contents = format!(
        "{}\r\n[Personal]\r\nNote=keep-me\r\n",
        e.data.templates[&ini.target]
    );
    fs::write(game.join(&ini.target), contents).unwrap();
    e.snapshot = Some(e.scan(&game).unwrap());
    let p = e.preview(vec![m.id], e.data.defaults()).unwrap();
    e.apply(&p.token).unwrap();
    assert_eq!(
        hash_file(&game.join(&binary.target)).unwrap(),
        binary.sha256
    );
    assert!(fs::read_to_string(game.join(&ini.target))
        .unwrap()
        .contains("Note=keep-me"));
}
#[test]
fn restore_requires_a_catalog_identity_for_the_backed_up_binary() {
    let (_temp, mut e) = fixture();
    let game = e.game.clone().unwrap();
    let old = b"historical test fixture";
    let sha = hash(old);
    let mod_id = e.data.catalog.mods[0].id.clone();
    let binary = e.data.catalog.mods[0]
        .files
        .iter_mut()
        .find(|f| f.kind == "binary")
        .unwrap();
    binary.previous_hashes.push(sha.clone());
    let target = game.join(&binary.target);
    fs::write(&target, old).unwrap();
    let view = e.inspect(Some(game.clone())).unwrap();
    let plan = e.preview(vec![mod_id], view.values).unwrap();
    e.apply(&plan.token).unwrap();
    let installed = e.scan(&game).unwrap().hashes;
    // Simulate a later release withdrawing its trust in this old binary.
    let binary = e.data.catalog.mods[0]
        .files
        .iter_mut()
        .find(|f| f.kind == "binary")
        .unwrap();
    binary.previous_hashes.retain(|h| h != &sha);
    assert!(e
        .restore_latest()
        .unwrap_err()
        .contains("Unrecognized binary"));
    assert_eq!(e.scan(&game).unwrap().hashes, installed);
}

#[test]
fn dangerous_names_and_paths_are_rejected() {
    for name in [
        "../DS2.exe",
        "C:\\Windows\\file",
        "con.ini",
        "thing:stream",
        "name.",
        ".hidden",
    ] {
        assert!(safe_name(name).is_err());
    }
    assert!(check_path(Path::new("relative")).is_err());
    safe_name("DS2_APAS.ini").unwrap();
}
#[test]
fn quarantined_old_builds_cannot_enter_or_leave_a_backup() {
    for id in ["apas-memory-costs", "climbing-power-gloves-range"] {
        let (_temp, mut e) = fixture();
        let game = e.game.clone().unwrap();
        let old = b"harmless historical file fixture";
        let sha = hash(old);
        let binary = e
            .data
            .catalog
            .mods
            .iter_mut()
            .find(|m| m.id == id)
            .unwrap()
            .files
            .iter_mut()
            .find(|f| f.kind == "binary")
            .unwrap();
        binary.previous_hashes.push(sha.clone());
        let target = game.join(&binary.target);
        let new_hash = binary.sha256.clone();
        fs::write(&target, old).unwrap();
        e.data
            .catalog
            .quarantined_binaries
            .insert(sha.clone(), id.into());
        let installed = e.inspect(Some(game.clone())).unwrap();
        assert!(installed.warnings.iter().any(|w| w.contains(id)));
        assert!(e
            .preview(vec![id.into()], installed.values.clone())
            .is_err());
        let remove = e.preview(vec![], installed.values.clone()).unwrap();
        assert!(e.apply(&remove.token).unwrap_err().contains("quarantine"));
        assert!(!game.join("DS2SuiteBackups").exists());
        assert_eq!(fs::read(&target).unwrap(), old);

        // Failed apply invalidates the snapshot. Refresh before the next test phase.
        assert!(e.snapshot.is_none());
        e.inspect(Some(game.clone())).unwrap();

        // A backup created before the release was quarantined is still on disk.
        e.data.catalog.quarantined_binaries.remove(&sha);
        let update = e.preview(vec![id.into()], installed.values).unwrap();
        e.apply(&update.token).unwrap();
        e.data.catalog.quarantined_binaries.insert(sha, id.into());
        assert!(e.restore_latest().unwrap_err().contains("quarantine"));
        assert_eq!(hash_file(&target).unwrap(), new_hash);
    }
}

#[test]
fn apas_update_preserves_all_settings_and_restores_previous_build() {
    let (_temp, mut e) = fixture();
    let m = e
        .data
        .catalog
        .mods
        .iter()
        .find(|m| m.id == "apas-memory-costs")
        .unwrap()
        .clone();
    let binary = m.files.iter().find(|f| f.kind == "binary").unwrap();
    let old = b"previous-apas-test-build";
    e.data
        .catalog
        .mods
        .iter_mut()
        .find(|m| m.id == "apas-memory-costs")
        .unwrap()
        .files
        .iter_mut()
        .find(|f| f.kind == "binary")
        .unwrap()
        .previous_hashes
        .push(hash(old));
    let game = e.game.clone().unwrap();
    let ini_name = "ds2_apas_memory_costs.ini";
    let previous = "; Personal APAS settings\r\n[APASMemoryCosts]\r\nEnabled=0\r\nGlobalCost=25 ; chosen cost\r\n[APASUnlocks]\r\nUnlockAll=1\r\nEarlyAccess=1\r\n[Personal]\r\nNote=keep-me\r\n";
    fs::write(game.join(&binary.target), old).unwrap();
    fs::write(game.join(ini_name), previous).unwrap();
    let view = e.inspect(Some(game.clone())).unwrap();
    let fields: Vec<_> = e
        .data
        .fields
        .iter()
        .filter(|f| f.mod_id == m.id)
        .cloned()
        .collect();
    assert_eq!(fields.len(), 5);
    for f in &fields {
        let expected = match f.key.as_str() {
            "Enabled" | "DebugLog" => "0",
            "GlobalCost" => "25",
            "UnlockAll" | "EarlyAccess" => "1",
            key => panic!("Unexpected APAS setting {key}"),
        };
        assert_eq!(view.values[&f.id], expected);
    }
    let plan = e.preview(vec![m.id], view.values.clone()).unwrap();
    e.apply(&plan.token).unwrap();
    assert_eq!(
        hash_file(&game.join(&binary.target)).unwrap(),
        binary.sha256
    );
    let contents = fs::read_to_string(game.join(ini_name)).unwrap();
    assert!(contents.contains("Note=keep-me") && contents.contains("; chosen cost"));
    let ini = Ini::parse(&contents);
    for f in &fields {
        assert_eq!(ini.get(f).unwrap(), view.values[&f.id]);
    }
    e.restore_latest().unwrap();
    assert_eq!(fs::read(game.join(&binary.target)).unwrap(), old);
    assert_eq!(fs::read_to_string(game.join(ini_name)).unwrap(), previous);
}
#[test]
fn game_change_blocks_application() {
    let (_temp, mut e) = fixture();
    let p = e
        .preview(vec![e.data.catalog.mods[0].id.clone()], e.data.defaults())
        .unwrap();
    fs::write(
        e.game.as_ref().unwrap().join("DS2.exe"),
        b"different game version",
    )
    .unwrap();
    assert!(e.apply(&p.token).is_err());
}

#[test]
fn every_exclusive_variant_is_detected_and_can_be_switched() {
    let (_temp, mut e) = fixture();
    let mut groups: BTreeMap<String, Vec<String>> = BTreeMap::new();
    for m in &e.data.catalog.mods {
        if let Some(g) = &m.exclusive_group {
            groups.entry(g.clone()).or_default().push(m.id.clone());
        }
    }
    let game = e.game.clone().unwrap();
    for ids in groups.values() {
        for id in ids.iter().chain(ids.iter().rev()) {
            let view = e.inspect(Some(game.clone())).unwrap();
            let plan = e.preview(vec![id.clone()], view.values).unwrap();
            e.apply(&plan.token).unwrap();
            let view = e.inspect(Some(game.clone())).unwrap();
            assert_eq!(
                view.installed
                    .iter()
                    .filter(|m| ids.contains(m))
                    .collect::<Vec<_>>(),
                vec![id]
            );
            assert!(
                !view
                    .warnings
                    .iter()
                    .any(|w| w.starts_with("Unknown or modified")),
                "{:?}",
                view.warnings
            );
        }
    }
}

#[test]
fn free_mining_switches_preserve_common_ini_and_restore_exact_previous_files() {
    let (_temp, mut e) = fixture();
    let stable = e
        .data
        .catalog
        .mods
        .iter()
        .find(|m| m.id == "infrastructure-one-unit")
        .unwrap()
        .clone();
    let binary = stable.files.iter().find(|f| f.kind == "binary").unwrap();
    let game = e.game.clone().unwrap();
    let ini_name = "ds2_infrastructure_one_unit.ini";
    let before = "; My construction settings\r\n[InfrastructureOneUnit]\r\nEnabled=1\r\nRemainingUnits=7\r\nRoadConstruction=0\r\nMineProductionCrystalCost=25 ; retained for standard mode\r\n[Personal]\r\nNote=keep-me\r\n";
    fs::write(
        game.join(&binary.target),
        fs::read(e.package.join(&binary.payload)).unwrap(),
    )
    .unwrap();
    fs::write(game.join(ini_name), before).unwrap();
    let fields: Vec<_> = e
        .data
        .fields
        .iter()
        .filter(|f| f.mod_id == stable.id)
        .cloned()
        .collect();
    let flag = fields
        .iter()
        .find(|f| f.key == "MineProductionFree")
        .unwrap();
    let view = e.inspect(Some(game.clone())).unwrap();
    assert!(view.installed.contains(&stable.id));
    let original_values = view.values.clone();
    let plan = e
        .preview(vec!["infrastructure-free-mining".into()], view.values)
        .unwrap();
    e.apply(&plan.token).unwrap();
    let content = fs::read_to_string(game.join(ini_name)).unwrap();
    let ini = Ini::parse(&content);
    assert_eq!(ini.get(flag).unwrap(), "1");
    for f in &fields {
        if f.id != flag.id {
            assert_eq!(ini.get(f).unwrap(), original_values[&f.id]);
        }
    }
    assert!(content.contains("Note=keep-me") && content.contains("; retained for standard mode"));
    e.restore_latest().unwrap();
    assert_eq!(fs::read_to_string(game.join(ini_name)).unwrap(), before);
    assert_eq!(
        hash_file(&game.join(&binary.target)).unwrap(),
        binary.sha256
    );
    for (id, expected) in [
        ("infrastructure-free-mining", "1"),
        ("infrastructure-one-unit", "0"),
    ] {
        let view = e.inspect(Some(game.clone())).unwrap();
        let p = e.preview(vec![id.into()], view.values).unwrap();
        e.apply(&p.token).unwrap();
        let view = e.inspect(Some(game.clone())).unwrap();
        assert_eq!(view.values[&flag.id], expected);
        assert!(view.installed.contains(&id.to_string()));
        for f in &fields {
            if f.id != flag.id {
                assert_eq!(view.values[&f.id], original_values[&f.id]);
            }
        }
    }
}

#[test]
fn old_profiles_migrate_retired_keys_without_losing_current_values() {
    let data = Data::load();
    let mut settings: Vec<_> = data
        .defaults()
        .into_iter()
        .filter(|(id, _)| !id.ends_with("|MineProductionFree"))
        .map(|(id, value)| Setting { id, value })
        .collect();
    settings.push(Setting {
        id: "retired-diagnostic|file.ini|Debug|OldFlag".into(),
        value: "ignored".into(),
    });
    let profile = Profile {
        schema_version: 1,
        values: settings,
    };
    assert_eq!(
        data.import_profile(profile.clone()).unwrap(),
        data.validate_values(&data.defaults()).unwrap()
    );
    let mut duplicate = profile.clone();
    duplicate.values.push(duplicate.values[0].clone());
    assert!(data.import_profile(duplicate).is_err());
    let mut invalid = profile;
    invalid.values[0].value = "bad\n[Injected]".into();
    assert!(data.import_profile(invalid).is_err());
}

#[test]
fn renamed_legacy_mods_are_selected_for_upgrade_and_restore() {
    let (_temp, mut e) = fixture();
    let game = e.game.clone().unwrap();
    let ids: Vec<_> = e
        .data
        .catalog
        .mods
        .iter()
        .filter(|m| !m.obsolete_files.is_empty())
        .map(|m| m.id.clone())
        .collect();
    for id in ids {
        let m = e.data.catalog.mods.iter_mut().find(|m| m.id == id).unwrap();
        let old = &mut m.obsolete_files[0];
        let raw = format!("old renamed binary for {id}").into_bytes();
        old.sha256 = hash(&raw);
        let target = old.target.clone();
        fs::write(game.join(&target), &raw).unwrap();
        let view = e.inspect(Some(game.clone())).unwrap();
        assert!(
            view.installed.contains(&id),
            "{id} was not selected for upgrade"
        );
        let plan = e.preview(view.installed, view.values).unwrap();
        e.apply(&plan.token).unwrap();
        assert!(!game.join(&target).exists());
        for f in &e
            .data
            .catalog
            .mods
            .iter()
            .find(|m| m.id == id)
            .unwrap()
            .files
        {
            assert!(game.join(&f.target).exists());
        }
        e.restore_latest().unwrap();
        assert_eq!(fs::read(game.join(&target)).unwrap(), raw);
        fs::remove_file(game.join(&target)).unwrap();
    }
}

#[test]
fn graphics_proxies_require_confirmation_and_never_become_install_targets() {
    let (_temp, mut e) = fixture();
    let game = e.game.clone().unwrap();
    let selected = vec![e.data.catalog.mods[0].id.clone()];
    fs::write(game.join("version.dll"), b"test-loader").unwrap();
    fs::write(game.join("dxgi.dll"), b"graphics proxy").unwrap();
    fs::write(game.join("winhttp.dll"), b"graphics helper").unwrap();
    let view = e.inspect(Some(game.clone())).unwrap();
    assert_eq!(view.auxiliary_proxies, ["winhttp.dll", "dxgi.dll"]);
    assert!(e.preview(selected.clone(), view.values.clone()).is_err());
    let plan = e
        .preview_with_proxies(selected.clone(), view.values, &view.auxiliary_proxies)
        .unwrap();
    e.apply(&plan.token).unwrap();
    assert!(!game.join("winmm.dll").exists());
    assert_eq!(fs::read(game.join("dxgi.dll")).unwrap(), b"graphics proxy");
    fs::write(game.join("dxgi.dll"), b"test-loader").unwrap();
    let view = e.inspect(Some(game.clone())).unwrap();
    assert!(e
        .preview_with_proxies(selected, view.values, &view.auxiliary_proxies)
        .err()
        .unwrap()
        .contains("Multiple ASI loaders"));
}

#[test]
fn beach_jump_reports_only_the_last_activation_of_an_installed_mod() {
    let (_temp, mut e) = fixture();
    let game = e.game.clone().unwrap();
    let log = game.join("ds2_beach_jump_with_cargo.log");
    let failed = "status=ENTRY_PATCH_FAILED\r\n";
    fs::write(&log, failed).unwrap();
    let inspect = |e: &mut Engine| {
        e.inspect(Some(game.clone()))
            .unwrap()
            .warnings
            .iter()
            .any(|w| w == BEACH_JUMP_WARNING)
    };
    assert!(!inspect(&mut e));
    let beach = e
        .data
        .catalog
        .mods
        .iter()
        .find(|m| m.id == "beach-jump-with-cargo")
        .unwrap();
    let binary = beach.files.iter().find(|f| f.kind == "binary").unwrap();
    fs::copy(e.package.join(&binary.payload), game.join(&binary.target)).unwrap();
    assert!(inspect(&mut e));
    fs::write(&log, "status=RESTART_REQUIRED\r\ndetails=restart\r\n").unwrap();
    assert!(inspect(&mut e));
    fs::write(&log, format!("{failed}status=ACTIVE\r\n")).unwrap();
    assert!(!inspect(&mut e));
}

#[test]
#[ignore = "requires DS2_LEGACY_BOOT_ASI and the extracted DS2_NEW_PACKAGE"]
fn released_boot_selector_upgrades_to_stable_with_custom_settings_and_restores() {
    let (_temp, mut e) = fixture();
    e.data = Data::load();
    e.data.catalog.game.supported_versions[0].sha256 = hash(b"test-game");
    e.package = PathBuf::from(std::env::var_os("DS2_NEW_PACKAGE").unwrap());
    let game = e.game.clone().unwrap();
    let legacy = fs::read(std::env::var_os("DS2_LEGACY_BOOT_ASI").unwrap()).unwrap();
    let crafting = e
        .data
        .catalog
        .mods
        .iter()
        .find(|m| m.id == "crafting-unlocks")
        .unwrap();
    let binary = crafting
        .files
        .iter()
        .find(|f| f.kind == "binary")
        .unwrap()
        .clone();
    assert!(binary.previous_hashes.contains(&hash(&legacy)));
    fs::write(game.join(&binary.target), &legacy).unwrap();
    let setting = |key: &str| {
        e.data
            .fields
            .iter()
            .find(|f| f.section == "AtlasEquipment" && f.key == key)
            .unwrap()
            .id
            .clone()
    };
    let boot = setting("BootAppearance");
    let bokka = setting("CombatBokkaSkeleton");
    let ini = game.join("ds2_crafting_unlocks.ini");
    let custom = "[AtlasEquipment]\r\nBootAppearance=Absolute Boots\r\nCombatBokkaSkeleton=0\r\n; personal note\r\n";
    fs::write(&ini, custom).unwrap();
    let view = e.inspect(Some(game.clone())).unwrap();
    assert_eq!(view.installed, ["crafting-unlocks"]);
    assert_eq!(view.values[&boot], "Absolute");
    assert_eq!(view.values[&bokka], "0");
    let selected = vec!["atlas-n02-exoskeleton".into(), "atlas-chiral-boots".into()];
    let plan = e.preview(selected, view.values).unwrap();
    assert!(plan.selected.contains(&"crafting-unlocks".into()));
    e.apply(&plan.token).unwrap();
    assert_eq!(
        hash_file(&game.join(&binary.target)).unwrap(),
        binary.sha256
    );
    assert!(fs::read_to_string(&ini)
        .unwrap()
        .contains("; personal note"));
    let updated = e.inspect(Some(game.clone())).unwrap();
    assert_eq!(updated.values[&boot], "Absolute");
    assert_eq!(updated.values[&bokka], "0");
    assert!(e
        .preview(updated.installed, updated.values)
        .unwrap()
        .changes
        .is_empty());
    e.restore_latest().unwrap();
    assert_eq!(fs::read(game.join(&binary.target)).unwrap(), legacy);
    assert_eq!(fs::read_to_string(ini).unwrap(), custom);
}

#[test]
fn remote_orders_preserves_an_existing_unmanaged_variant_and_its_ini() {
    let (_temp, mut e) = fixture();
    let game = e.game.clone().unwrap();
    let id = "remote-orders-overlay".to_string();
    let asi = game.join("DS2_Remote_Orders_Overlay.asi");
    let ini = game.join("DS2_Remote_Orders_Overlay.ini");
    let existing = b"existing unmanaged Remote Orders build";
    let mut encoded = vec![0xff, 0xfe];
    encoded.extend(
        "[Overlay]\r\nScale=1.45\r\n; personal scale\r\n"
            .encode_utf16()
            .flat_map(u16::to_le_bytes),
    );
    fs::write(&asi, existing).unwrap();
    fs::write(&ini, &encoded).unwrap();
    let state = e.inspect(Some(game.clone())).unwrap();
    for variant in [id, "remote-orders-scaled".into()] {
        assert!(!state.installed.contains(&variant));
        assert!(e.preview(vec![variant], state.values.clone()).is_err());
    }
    let plan = e
        .preview(vec!["all-containers-small".into()], state.values)
        .unwrap();
    e.apply(&plan.token).unwrap();
    assert_eq!(fs::read(asi).unwrap(), existing);
    assert_eq!(fs::read(ini).unwrap(), encoded);
}

#[test]
fn remote_v4_preserves_custom_scale_and_utf16_ini() {
    assert!(Data::load().known_binary(
        "DS2_Remote_Orders_Overlay.asi",
        "6D8E1F906ADDFA619DD9A9083BD94D8F026AC06FC8BB85B4309801DD17ACB2C1",
    ));
    let (_temp, mut e) = fixture();
    let game = e.game.clone().unwrap();
    let v4 = e
        .data
        .catalog
        .mods
        .iter()
        .find(|m| m.id == "remote-orders-scaled")
        .unwrap()
        .clone();
    let binary = &v4.files[0];
    fs::copy(e.package.join(&binary.payload), game.join(&binary.target)).unwrap();
    let scale = e
        .data
        .fields
        .iter()
        .find(|f| f.only_for.as_ref() == Some(&v4.id) && f.key == "Scale")
        .unwrap()
        .clone();
    let txt = "[Overlay]\r\nScale=1.45\r\n; Höhe\r\n[Localization]\r\nLanguage=de\r\n";
    let mut encoded = vec![0xff, 0xfe];
    encoded.extend(txt.encode_utf16().flat_map(u16::to_le_bytes));
    fs::write(game.join(&scale.target), encoded).unwrap();
    let view = e.inspect(Some(game.clone())).unwrap();
    assert!(view.installed.contains(&v4.id));
    assert!(!view
        .installed
        .iter()
        .any(|id| id == "remote-orders-overlay"));
    assert_eq!(view.values[&scale.id], "1.45");
    let mut both = view.installed.clone();
    both.push("remote-orders-overlay".into());
    assert!(e.preview(both, view.values.clone()).is_err());
    let plan = e.preview(view.installed, view.values).unwrap();
    e.apply(&plan.token).unwrap();
    let after = fs::read(game.join(&scale.target)).unwrap();
    assert!(after.starts_with(&[0xff, 0xfe]));
    let saved = decode(&after).unwrap();
    for line in txt.lines() {
        assert!(saved.lines().any(|value| value == line), "{line}");
    }
}

/// Release check using extracted archives and real binaries, in a temporary game folder.
#[test]
#[ignore = "requires the previous package, new package and standalone migration samples"]
fn published_binaries_upgrade_without_losing_settings_or_originals() {
    let path = |var| PathBuf::from(std::env::var_os(var).unwrap());
    let old = path("DS2_PREVIOUS_PACKAGE");
    let standalones = path("DS2_MIGRATION_SAMPLES");
    let (_temp, mut e) = fixture();
    e.data = Data::load();
    e.data.catalog.game.supported_versions[0].sha256 = hash(b"test-game");
    e.package = path("DS2_NEW_PACKAGE");
    e.verify_package().unwrap();
    let game = e.game.clone().unwrap();
    let legacy_mods = [
        "tri-cruiser-cargo-capacity",
        "extended-bt-cord-cutting-range",
    ];
    let installed_mods = [
        "pickup-cargo-capacity",
        "climbing-power-gloves-range",
        "lost-cargo-likes-booster",
        "chiral-bandwidth-costs",
        "remote-orders-overlay",
        "crafting-unlocks",
        "atlas-chiral-boots",
        "apas-memory-costs",
        "infrastructure-free-mining",
    ];
    for id in legacy_mods {
        let legacy = &e
            .data
            .catalog
            .mods
            .iter()
            .find(|m| m.id == id)
            .unwrap()
            .obsolete_files[0];
        let raw = fs::read(standalones.join(&legacy.target)).unwrap();
        assert_eq!(hash(&raw), legacy.sha256);
        fs::write(game.join(&legacy.target), raw).unwrap();
    }
    for id in installed_mods {
        let m = e.data.catalog.mods.iter().find(|m| m.id == id).unwrap();
        for f in &m.files {
            fs::copy(old.join(&f.payload), game.join(&f.target)).unwrap();
        }
    }
    fs::copy(
        old.join(&e.data.catalog.loader.payload),
        game.join("version.dll"),
    )
    .unwrap();
    let pickup_ini = game.join("PickupCargoCapacity.ini");
    fs::write(
        &pickup_ini,
        "; my pickup\r\n[PickupCargoCapacity]\r\nCapacityUnits=480\r\nRearIndicatorScaling=0\r\n",
    )
    .unwrap();
    let cfg = "ds2_lost_cargo_likes_booster.ini";
    let bandwidth_ini = game.join("ds2_chiral_bandwidth_costs.ini");
    fs::write(&bandwidth_ini, b"[ChiralBandwidthCosts]\r\nPostbox=13\r\n").unwrap();
    let glove_ini = game.join("ds2_climbing_gloves_range.ini");
    fs::write(&glove_ini, b"[ClimbingGlovesRange]\r\nLevel1RangeMeters=8\r\nLevel2RangeMeters=10\r\n[CombatGloves]\r\nEnableCargoPickup=0\r\n").unwrap();
    fs::write(
        game.join(cfg),
        "; my profile\r\n[LostCargoLikesBooster]\r\nExtraLikes=12345\r\n",
    )
    .unwrap();
    let original = e.scan(&game).unwrap();
    let mut view = e.inspect(Some(game.clone())).unwrap();
    for id in legacy_mods.into_iter().chain(installed_mods) {
        assert!(view.installed.contains(&id.into()), "missed {id}");
    }
    view.installed.push("all-containers-small".into());
    let plan = e.preview(view.installed, view.values).unwrap();
    e.apply(&plan.token).unwrap();
    let current = e.inspect(Some(game.clone())).unwrap();
    assert!(fs::read_to_string(&bandwidth_ini)
        .unwrap()
        .contains("Postbox=13"));
    let pickup = fs::read_to_string(&pickup_ini).unwrap();
    for expected in [
        "; my pickup",
        "CapacityUnits=480",
        "RearIndicatorScaling=0",
        "MaxCargoItems=0",
        "MenuCapacityScaling=1",
    ] {
        assert!(
            pickup.lines().any(|line| line == expected),
            "Missing {expected}"
        );
    }
    for id in [
        "pickup-cargo-capacity",
        "lost-cargo-likes-booster",
        "chiral-bandwidth-costs",
        "atlas-chiral-boots",
        "crafting-unlocks",
    ] {
        let binary = e
            .data
            .catalog
            .mods
            .iter()
            .find(|m| m.id == id)
            .unwrap()
            .files
            .iter()
            .find(|f| f.kind == "binary")
            .unwrap();
        assert_eq!(
            hash_file(&game.join(&binary.target)).unwrap(),
            binary.sha256
        );
    }
    let gloves = e
        .data
        .catalog
        .mods
        .iter()
        .find(|m| m.id == "climbing-power-gloves-range")
        .unwrap();
    assert_eq!(
        hash_file(&game.join(&gloves.files[0].target)).unwrap(),
        gloves.files[0].sha256
    );
    let updated_ini = Ini::parse(&fs::read_to_string(glove_ini).unwrap());
    for (key, expected) in [
        ("Level1RangeMeters", "8"),
        ("Level2RangeMeters", "10"),
        ("EnableCargoPickup", "0"),
    ] {
        let field = e
            .data
            .fields
            .iter()
            .find(|f| f.mod_id == gloves.id && f.key == key)
            .unwrap();
        assert_eq!(updated_ini.get(field).as_deref(), Some(expected));
    }
    assert!(current.installed.contains(&"all-containers-small".into()));
    assert!(fs::read_to_string(game.join(cfg))
        .unwrap()
        .contains("ExtraLikes=12345"));
    for id in legacy_mods {
        let m = e.data.catalog.mods.iter().find(|m| m.id == id).unwrap();
        assert!(!game.join(&m.obsolete_files[0].target).exists());
        assert_eq!(
            hash_file(&game.join(&m.files[0].target)).unwrap(),
            m.files[0].sha256
        );
    }
    let repeat = e.preview(current.installed, current.values).unwrap();
    assert!(repeat.changes.is_empty());
    e.restore_latest().unwrap();
    assert_eq!(e.scan(&game).unwrap().hashes, original.hashes);
}

#[test]
#[ignore = "requires DS2_PREVIOUS_PAYLOAD"]
fn local_updates_restore_each_changed_binary_and_its_configuration() {
    let old_inputs = PathBuf::from(std::env::var_os("DS2_PREVIOUS_PAYLOAD").unwrap());
    let catalog = Data::load().catalog;
    let mut changed = 0;
    for m in catalog.mods {
        let binary = m.files.iter().find(|f| f.kind == "binary").unwrap();
        let old = old_inputs.join(&binary.payload);
        if !old.exists() && matches!(m.id.as_str(), "catapult-pod-range" | "backpack-visibility") {
            continue;
        }
        let old_hash = hash_file(&old).unwrap();
        if old_hash == binary.sha256 {
            continue;
        }
        assert!(binary.previous_hashes.contains(&old_hash), "{}", m.id);
        let temp = tempfile::tempdir().unwrap();
        let game = temp.path().join("game");
        fs::create_dir(&game).unwrap();
        fs::write(game.join("DS2.exe"), b"test-game").unwrap();
        let mut e = Engine::new();
        e.package = PathBuf::from(std::env::var_os("DS2_NEW_PACKAGE").unwrap());
        e.data.catalog.game.supported_versions[0].sha256 = hash(b"test-game");
        e.settings_dir = temp.path().join("profile");
        fs::copy(old, game.join(&binary.target)).unwrap();
        let config = m.files.iter().find(|f| f.kind == "config");
        let previous_ini = config.map(|f| {
            let mut bytes = fs::read(old_inputs.join(&f.payload)).unwrap();
            bytes.extend_from_slice(b"\r\n[Personal]\r\nNote=original-local-setting\r\n");
            fs::write(game.join(&f.target), &bytes).unwrap();
            bytes
        });
        let view = e.inspect(Some(game.clone())).unwrap();
        assert!(view.supported && view.installed.contains(&m.id), "{}", m.id);
        let plan = e.preview(vec![m.id.clone()], view.values).unwrap();
        e.apply(&plan.token).unwrap();
        assert_eq!(
            hash_file(&game.join(&binary.target)).unwrap(),
            binary.sha256,
            "{}",
            m.id
        );
        if let Some(f) = config {
            let installed_ini = fs::read_to_string(game.join(&f.target)).unwrap();
            assert!(
                installed_ini.contains("Note=original-local-setting"),
                "{}",
                m.id
            );
        }
        e.restore_latest().unwrap();
        assert_eq!(
            hash_file(&game.join(&binary.target)).unwrap(),
            old_hash,
            "{}",
            m.id
        );
        if let (Some(f), Some(bytes)) = (config, previous_ini) {
            assert_eq!(fs::read(game.join(&f.target)).unwrap(), bytes, "{}", m.id);
        }
        changed += 1;
    }
    let expected = std::env::var("DS2_EXPECTED_CHANGED_COMPONENTS")
        .map(|n| {
            n.parse::<usize>()
                .expect("Invalid expected component count")
        })
        .unwrap_or(23);
    assert_eq!(changed, expected);
}

#[test]
fn failed_scan_invalidates_previous_snapshot_and_plan() {
    let (temp, mut e) = fixture();
    let good = e.game.clone().unwrap();
    let selection = chosen(&e);
    let values = e.data.defaults();
    let plan = e.preview(selection.clone(), values.clone()).unwrap();
    let bad = temp.path().join("not-a-game");
    fs::create_dir(&bad).unwrap();
    assert!(e.inspect(Some(bad)).is_err());
    assert_eq!(e.game.as_ref(), Some(&good));
    assert!(e.snapshot.is_none());
    assert!(!e.supported);
    assert!(e.apply(&plan.token).is_err());
    assert!(e.preview(selection, values).is_err());
    assert!(e.inspect(None).unwrap().supported);
}

#[test]
fn mod_status_distinguishes_absent_current_outdated_missing_and_unknown() {
    let (_temp, mut e) = fixture();
    let game = e.game.clone().unwrap();
    let m = e
        .data
        .catalog
        .mods
        .iter()
        .find(|m| m.id == "pickup-cargo-capacity")
        .unwrap()
        .clone();
    let binary = m.files.iter().find(|f| f.kind != "config").unwrap();
    let ini = m.files.iter().find(|f| f.kind == "config").unwrap();
    assert_eq!(e.inspect(None).unwrap().mod_status[&m.id], "absent");
    fs::copy(e.package.join(&binary.payload), game.join(&binary.target)).unwrap();
    assert_eq!(e.inspect(None).unwrap().mod_status[&m.id], "incomplete");
    fs::write(game.join(&ini.target), b"").unwrap();
    assert_eq!(e.inspect(None).unwrap().mod_status[&m.id], "current");
    let old = b"old-version-test";
    e.data
        .catalog
        .mods
        .iter_mut()
        .find(|x| x.id == m.id)
        .unwrap()
        .files
        .iter_mut()
        .find(|f| f.target == binary.target)
        .unwrap()
        .previous_hashes
        .push(hash(old));
    fs::write(game.join(&binary.target), old).unwrap();
    assert_eq!(e.inspect(None).unwrap().mod_status[&m.id], "outdated");
    fs::write(game.join(&binary.target), b"unknown-version-test").unwrap();
    assert_eq!(e.inspect(None).unwrap().mod_status[&m.id], "unknown");
}

fn interrupted_journal(e: &Engine, status: &str) -> (PathBuf, Journal) {
    let root = e.game.as_ref().unwrap().join("DS2SuiteBackups");
    let id = id();
    let folder = root.join(&id);
    fs::create_dir_all(&folder).unwrap();
    let j = Journal {
        version: 1,
        id,
        status: status.into(),
        changes: Vec::new(),
    };
    fs::write(
        folder.join("transaction.json"),
        serde_json::to_vec(&j).unwrap(),
    )
    .unwrap();
    (folder, j)
}
#[test]
fn recovery_with_nothing_to_restore_unblocks_future_installation() {
    for status in ["prepared", "applying", "recovery-required"] {
        let (_temp, mut e) = fixture();
        let game = e.game.clone().unwrap();
        let (folder, _) = interrupted_journal(&e, status);
        let view = e.inspect(None).unwrap();
        assert!(view.backup_available);
        assert!(e.preview(chosen(&e), view.values.clone()).is_err());
        assert!(e.restore_latest().unwrap().contains("recovered"));
        let journal: Journal =
            serde_json::from_slice(&fs::read(folder.join("transaction.json")).unwrap()).unwrap();
        assert_eq!(journal.status, "rolled-back");
        assert!(e.latest_journal(&game).unwrap().is_none());
        e.inspect(None).unwrap();
        assert!(e.preview(chosen(&e), view.values).is_ok());
    }
}
#[test]
fn newly_interrupted_transaction_blocks_a_preexisting_plan() {
    let (_temp, mut e) = fixture();
    let game = e.game.clone().unwrap();
    let before = e.scan(&game).unwrap().hashes;
    let plan = e.preview(chosen(&e), e.data.defaults()).unwrap();
    interrupted_journal(&e, "applying");
    assert!(e.apply(&plan.token).unwrap_err().contains("interrupted"));
    assert_eq!(e.scan(&game).unwrap().hashes, before);
}
#[test]
fn restore_rejects_a_journal_changed_since_validation() {
    let (_temp, e) = fixture();
    let game = e.game.clone().unwrap();
    let (folder, original) = interrupted_journal(&e, "applying");
    let mut changed = original.clone();
    changed.status = "recovery-required".into();
    fs::write(
        folder.join("transaction.json"),
        serde_json::to_vec(&changed).unwrap(),
    )
    .unwrap();
    assert!(e
        .commit_inner(
            &game,
            &[],
            &BTreeMap::new(),
            None,
            Some((&folder, &original))
        )
        .unwrap_err()
        .contains("Backup changed"));
}
#[test]
fn unrecognized_journal_status_does_not_get_silently_ignored() {
    let (_temp, mut e) = fixture();
    interrupted_journal(&e, "invalid");
    assert!(e
        .inspect(None)
        .err()
        .unwrap()
        .contains("Invalid backup journal status"));
}
#[test]
fn file_reads_are_bounded_and_missing_files_remain_optional() {
    let temp = tempfile::tempdir().unwrap();
    let file = temp.path().join("profile.json");
    assert!(read_limited(&file, 4).unwrap().is_none());
    fs::write(&file, b"1234").unwrap();
    assert_eq!(read_limited(&file, 4).unwrap().unwrap(), b"1234");
    fs::write(&file, b"12345").unwrap();
    assert!(read_limited(&file, 4).is_err());
}

#[test]
fn game_start_during_transaction_defers_rollback() {
    let (_temp, mut e) = fixture();
    e.preview(chosen(&e), e.data.defaults()).unwrap();
    let plan = e.plan.clone().unwrap();
    assert!(plan.changes.len() > 1);
    let game = e.game.clone().unwrap();
    let mut checks = 0;
    let error = e
        .commit_with_game_state(&game, &plan.changes, &plan.expected, None, None, || {
            checks += 1;
            Ok(checks >= 4)
        })
        .unwrap_err();
    assert!(error.contains("recovery-required"), "{error}");
    let (_, journal) = e.latest_journal(&game).unwrap().unwrap();
    assert_eq!(journal.status, "recovery-required");
    let first = &plan.changes[0];
    // No rollback write while the game reports running.
    assert_eq!(read(&game.join(&first.name)).unwrap(), first.after);
    for c in &plan.changes[1..] {
        assert_eq!(read(&game.join(&c.name)).unwrap(), c.before);
    }
}

#[test]
fn partial_recovery_cannot_restore_interrupted_state() {
    let (_temp, mut e) = fixture();
    e.preview(chosen(&e), e.data.defaults()).unwrap();
    let plan = e.plan.clone().unwrap();
    let game = e.game.clone().unwrap();
    let (folder, mut journal) = interrupted_journal(&e, "recovery-required");
    let first = &plan.changes[0];
    journal.changes.push(JournalChange {
        name: first.name.clone(),
        before_hash: first.before_hash.clone(),
        after_hash: first.after_hash.clone(),
    });
    if let Some(before) = &first.before {
        fs::write(folder.join(&first.name), before).unwrap();
    }
    fs::write(
        folder.join("transaction.json"),
        serde_json::to_vec(&journal).unwrap(),
    )
    .unwrap();
    set_file(&game.join(&first.name), first.after.as_deref()).unwrap();
    e.restore_latest().unwrap();
    assert_eq!(read(&game.join(&first.name)).unwrap(), first.before);
    assert!(e.latest_journal(&game).unwrap().is_none());
    assert!(e.restore_latest().is_err());
    assert_eq!(read(&game.join(&first.name)).unwrap(), first.before);
}

#[test]
fn process_enumeration_failure_defers_rollback() {
    let (_temp, mut e) = fixture();
    e.preview(chosen(&e), e.data.defaults()).unwrap();
    let plan = e.plan.clone().unwrap();
    let game = e.game.clone().unwrap();
    let mut checks = 0;
    let error = e
        .commit_with_game_state(&game, &plan.changes, &plan.expected, None, None, || {
            checks += 1;
            if checks >= 4 {
                Err("Process enumeration failed".into())
            } else {
                Ok(false)
            }
        })
        .unwrap_err();
    assert!(error.contains("recovery-required"), "{error}");
    let first = &plan.changes[0];
    assert_eq!(read(&game.join(&first.name)).unwrap(), first.after);
    assert_eq!(
        e.latest_journal(&game).unwrap().unwrap().1.status,
        "recovery-required"
    );
}

#[test]
fn partial_recovery_can_resume_after_game_starts() {
    let (_temp, mut e) = fixture();
    e.preview(chosen(&e), e.data.defaults()).unwrap();
    let plan = e.plan.clone().unwrap();
    let game = e.game.clone().unwrap();
    let (folder, mut journal) = interrupted_journal(&e, "recovery-required");
    let mut restore = Vec::new();
    let mut expected = BTreeMap::new();
    for c in &plan.changes[..2] {
        journal.changes.push(JournalChange {
            name: c.name.clone(),
            before_hash: c.before_hash.clone(),
            after_hash: c.after_hash.clone(),
        });
        if let Some(before) = &c.before {
            fs::write(folder.join(&c.name), before).unwrap();
        }
        set_file(&game.join(&c.name), c.after.as_deref()).unwrap();
        expected.insert(c.name.clone(), c.after_hash.clone());
        restore.push(Change {
            name: c.name.clone(),
            before: c.after.clone(),
            after: c.before.clone(),
            before_hash: c.after_hash.clone(),
            after_hash: c.before_hash.clone(),
            reason: "Recover".into(),
        });
    }
    fs::write(
        folder.join("transaction.json"),
        serde_json::to_vec(&journal).unwrap(),
    )
    .unwrap();
    let mut checks = 0;
    let error = e
        .commit_with_game_state(
            &game,
            &restore,
            &expected,
            None,
            Some((&folder, &journal)),
            || {
                checks += 1;
                Ok(checks >= 3)
            },
        )
        .unwrap_err();
    assert!(error.contains("Close Death Stranding 2"), "{error}");
    assert_eq!(
        read(&game.join(&restore[0].name)).unwrap(),
        restore[0].after
    );
    assert_eq!(
        read(&game.join(&restore[1].name)).unwrap(),
        restore[1].before
    );
    assert_eq!(
        e.latest_journal(&game).unwrap().unwrap().1.status,
        "recovery-required"
    );
    e.restore_latest().unwrap();
    for c in &restore {
        assert_eq!(read(&game.join(&c.name)).unwrap(), c.after);
    }
    assert!(e.latest_journal(&game).unwrap().is_none());
}

#[test]
fn lone_dxgi_requires_review_and_survives_apply_and_restore() {
    let (_temp, mut e) = fixture();
    let game = e.game.clone().unwrap();
    let proxy = game.join("dxgi.dll");
    let original = b"unidentified local graphics file";
    fs::write(&proxy, original).unwrap();
    let view = e.inspect(Some(game.clone())).unwrap();
    assert_eq!(view.auxiliary_proxies, ["dxgi.dll"]);
    let selected = vec!["catapult-pod-range".to_string()];
    assert!(e.preview(selected.clone(), view.values.clone()).is_err());
    assert!(!game.join(&e.data.catalog.loader.file_name).exists());
    let plan = e.preview_with_proxies(selected, view.values, &view.auxiliary_proxies).unwrap();
    assert!(!plan.changes.iter().any(|c| c.name.eq_ignore_ascii_case("dxgi.dll")));
    e.apply(&plan.token).unwrap();
    assert!(game.join(&e.data.catalog.loader.file_name).is_file());
    assert_eq!(fs::read(&proxy).unwrap(), original);
    e.restore_latest().unwrap();
    assert_eq!(fs::read(&proxy).unwrap(), original);
    assert!(!game.join(&e.data.catalog.loader.file_name).exists());
}

#[test]
fn backpack_visibility_respects_classic_and_catapult_rejects_invalid_ranges() {
    let data = Data::load();
    let addon = "backpack-visibility".to_string();
    let clean = "high-density-backpack-modules".to_string();
    let classic = "high-density-backpack-classic".to_string();
    let automatic = data.selected(std::slice::from_ref(&addon)).unwrap();
    assert_eq!(automatic, BTreeSet::from([addon.clone(), clean]));
    let requested = [addon, classic];
    assert_eq!(data.selected(&requested).unwrap(), BTreeSet::from(requested));
    let field = data.fields.iter().find(|f| f.mod_id == "catapult-pod-range" && f.key == "RangeMeters").unwrap();
    assert_eq!(field.default_value,"600");
    for input in ["350", "351", "600", "1300", "1500"] {
        assert_eq!(field.normalize(input).unwrap(), input);
    }
    for input in ["349", "350.5", "1501", "-1"] {
        assert!(field.normalize(input).is_err());
    }
}
