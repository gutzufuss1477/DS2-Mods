'use strict';
const data=window.DS2_DATA;
const $=id=>document.getElementById(id);
const languages=['en','de','fr','es','it','zh-CN','ja','ko','pt-BR','ru'];
let lang=localStorage.getItem('ds2-language')||languages.find(l=>navigator.language.toLowerCase().startsWith(l.toLowerCase()))||'en';
if(!languages.includes(lang))lang='en';
let view=null,values=Object.fromEntries(data.fields.map(f=>[f.id,f.defaultValue])),selected=new Set(),active=data.catalog.mods[0].id,busy=false,plan=null;
let baseline=null;
const selectionKey=()=>[...selected].sort().join("|");
const valuesKey=()=>JSON.stringify(data.fields.map(f=>values[f.id]));
function dirty(){return !!baseline&&(selectionKey()!==baseline.selection||valuesKey()!==baseline.values);}
function updateDirty(){
 const node=$('dirty-state');node.hidden=!dirty();
 node.textContent=t('Unsaved changes');
}
function ask(question,action){
 const dialog=$('question');
 $('question-text').textContent=t(question);
 $('question-yes').textContent=t(action);
 return new Promise(resolve=>{
  dialog.returnValue='cancel';
  dialog.addEventListener('close',()=>resolve(dialog.returnValue==='yes'),{once:true});
  dialog.showModal();
 });
}
const extra={
 'Write access to the game backup folder is required.':['Write access to the game backup folder is required.','Zum Speichern der Sicherung werden Schreibrechte im Spielordner benötigt.','Un accès en écriture au dossier des sauvegardes du jeu est nécessaire.','Se necesita permiso de escritura en la carpeta de copias de seguridad del juego.','Serve il permesso di scrittura nella cartella dei backup del gioco.','需要游戏备份目录的写入权限。','ゲームのバックアップフォルダーへの書き込み権限が必要です。','게임 백업 폴더에 쓰기 권한이 필요합니다.','É necessária permissão de gravação na pasta de backups do jogo.','Требуется разрешение на запись в папку резервных копий игры.'],
 'Game folder':['Game folder','Spielordner','Dossier du jeu','Carpeta del juego','Cartella del gioco','游戏文件夹','ゲームフォルダー','게임 폴더','Pasta do jogo','Папка игры'],
 'Browse…':['Browse…','Durchsuchen …','Parcourir…','Examinar…','Sfoglia…','浏览…','参照…','찾아보기…','Procurar…','Обзор…'],
 'Reset to defaults':['Reset to defaults','Standardwerte','Valeurs par défaut','Valores predeterminados','Valori predefiniti','恢复默认','既定値に戻す','기본값 복원','Restaurar padrões','Сбросить настройки'],
 'Import profile':['Import profile','Profil laden','Importer un profil','Importar perfil','Importa profilo','导入配置','プロファイルを読込','프로필 가져오기','Importar perfil','Импорт профиля'],
 'Export profile':['Export profile','Profil exportieren','Exporter un profil','Exportar perfil','Esporta profilo','导出配置','プロファイルを保存','프로필 내보내기','Exportar perfil','Экспорт профиля'],
 'Restore backup':['Restore backup','Backup wiederherstellen','Restaurer la sauvegarde','Restaurar copia','Ripristina backup','恢复备份','バックアップを復元','백업 복원','Restaurar backup','Восстановить резервную копию'],
 'Search mods':['Search mods','Mods suchen','Rechercher des mods','Buscar mods','Cerca mod','搜索模组','Modを検索','모드 검색','Buscar mods','Поиск модов'],
 'Search settings':['Search settings','Einstellungen suchen','Rechercher un réglage','Buscar ajustes','Cerca impostazioni','搜索设置','設定を検索','설정 검색','Buscar configurações','Поиск настроек'],
 'Preview only':['Unpublished test build','Unveröffentlichter Testbuild','Version de test non publiée','Versión de prueba sin publicar','Build di test non pubblicata','未发布的测试版本','未公開のテストビルド','비공개 테스트 빌드','Versão de teste não publicada','Неопубликованная тестовая сборка'],
 'Checking…':['Checking…','Wird geprüft …','Vérification…','Comprobando…','Verifica…','正在检查…','確認中…','확인 중…','Verificando…','Проверка…'],
 'Supported game build':['Supported game build','Unterstützte Spielversion','Version du jeu compatible','Versión del juego compatible','Versione del gioco supportata','支持的游戏版本','対応ゲームバージョン','지원되는 게임 버전','Versão do jogo compatível','Поддерживаемая версия игры'],
 'Browser preview — no game files accessed':['Browser preview — no game files accessed','Browser-Vorschau – kein Zugriff auf Spieldateien','Aperçu navigateur — aucun accès aux fichiers du jeu','Vista del navegador — sin acceso al juego','Anteprima browser — nessun accesso ai file di gioco','浏览器预览 — 不访问游戏文件','ブラウザプレビュー — ゲームファイルへのアクセスなし','브라우저 미리보기 — 게임 파일 접근 없음','Prévia no navegador — sem acesso aos arquivos do jogo','Предпросмотр — без доступа к файлам игры'],
 'selected':['selected','ausgewählt','sélectionnés','seleccionados','selezionate','已选择','選択済み','선택됨','selecionados','выбрано'],
 'Installed':['Installed','Installiert','Installé','Instalado','Installata','已安装','インストール済み','설치됨','Instalado','Установлено']
};
function t(s,de){return extra[s]?.[languages.indexOf(lang)]??data.locales[lang]?.[s]??(lang==='de'&&de?de:s);}
const el=(tag,cls,content)=>{const e=document.createElement(tag);if(cls)e.className=cls;if(content!=null)e.textContent=content;return e;};
function message(s,error=false){$('message').hidden=!s;$('message').textContent=s;$('message').className=error?'error':'';}
function status(){document.querySelectorAll('button,input,select').forEach(b=>b.disabled=busy);$('apply').disabled=busy||!view?.gamePath||!view.supported||view.running||!view.payloadReady;$('restore').disabled=busy||!view?.backupAvailable||view.running;$('busy').hidden=!busy;$('busy').textContent=t('Checking…');}
async function run(fn){if(busy)return;busy=true;status();try{await fn();}catch(e){message(t(typeof e==='string'?e:e.message),true);}finally{busy=false;status();}}
async function invoke(command,args={}){if(!window.__TAURI__?.core?.invoke)throw Error(t('Browser preview — no game files accessed'));return window.__TAURI__.core.invoke(command,args);}
async function inspect(path=null){let result;try{result=await invoke('inspect',{path});}catch(e){view=null;render();throw e;}view=result;$('proxy-confirm').checked=false;$('proxy-review').hidden=!result.auxiliaryProxies.length;$('proxy-names').textContent=result.auxiliaryProxies.join(', ');values={...result.values};selected=new Set(result.installed);baseline={selection:selectionKey(),values:valuesKey()};message(result.warnings.map(w => t(w)).join('\n'));render();}
function visibleField(field, mod) {
 return field.onlyFor ? field.onlyFor === mod.id : field.modId === (mod.settingsModId || mod.id);
}
function dependency(id) {
 return data.catalog.mods.find(m => m.provides === id && selected.has(m.id)) ||
        data.catalog.mods.find(m => m.id === id);
}
function choose(mod, on) {
 if (on) {
  if (mod.exclusiveGroup) {
   for (const m of data.catalog.mods) if (m.exclusiveGroup === mod.exclusiveGroup) selected.delete(m.id);
  }
  const add = m => {
   for (const id of m.requires || []) add(dependency(id));
   selected.add(m.id);
  };
  add(mod);
 } else {
  selected.delete(mod.id);
  let changed;
  do {
   changed = false;
   for (const m of data.catalog.mods) {
    if (selected.has(m.id) && (m.requires || []).some(id => !selected.has(dependency(id).id))) {
     selected.delete(m.id);
     changed = true;
    }
   }
  } while (changed);
 }
 renderMods();
}
function renderMods(){const list=$('mod-list');list.replaceChildren();const query=$('search').value.toLowerCase();let category='';for(const m of [...data.catalog.mods].sort((a,b)=>a.category.localeCompare(b.category))){if(query&&![m.name,m.description,t(m.name),t(m.description)].some(s=>s?.toLowerCase().includes(query)))continue;if(m.category!==category){list.append(el('div','category',t(m.category,m.categoryDe)));category=m.category;}const row=el('div','mod'+(m.id===active?' active':''));const check=el('input');check.type='checkbox';check.checked=selected.has(m.id);check.setAttribute('aria-label',t(m.name));check.disabled=busy;check.onchange=()=>choose(m,check.checked);const button=el('button');button.append(el('strong','',t(m.name)));const info=el('small','',m.version);const state=view?.modStatus?.[m.id];const stateLabels={current:'Up to date',outdated:'Update available',incomplete:'Incomplete installation',unknown:'Unknown or modified files',absent:'Not installed'};if(state){info.append(el('span','mod-state '+state,' · '+t(stateLabels[state])));}button.append(info);button.onclick=()=>{active=m.id;renderMods();renderFields();};row.append(check,button);list.append(row);}$('selected-count').textContent=selected.size+' '+t('selected');updateDirty();}
function renderFields(){const mod=data.catalog.mods.find(m=>m.id===active);$('mod-title').textContent=t(mod.name);$('mod-description').textContent=t(mod.description,mod.descriptionDe);const container=$('fields');container.replaceChildren();const query=$('settings-search').value.toLowerCase();const fields=data.fields.filter(f=>visibleField(f,mod)&&!f.managedByVariant&&!(mod.hiddenSettings||[]).includes(f.id)&&(!f.advanced||$('advanced').checked)&&(!query||[f.key,f.section,f.label,t(f.label),t(f.description)].some(s=>s?.toLowerCase().includes(query))));let section='';for(const f of fields){if(f.section!==section){container.append(el('h3','group-title',t(f.group||f.section,f.groupDe)));section=f.section;}const row=el('div','field');const desc=el('div');const label=el('label','',t(f.label,f.labelDe));const controlId='setting-'+data.fields.indexOf(f);label.htmlFor=controlId;desc.append(label);if(f.description)desc.append(el('p','',t(f.description,f.descriptionDe)));let input;
 if(f.type==='bool'){input=el('input');input.type='checkbox';input.checked=values[f.id]==='1';input.onchange=()=>{values[f.id]=input.checked?'1':'0';updateDirty();};}
 else if(f.type==='choice'){input=el('select');for(const c of f.choices){const option=el('option','',t(c));option.value=c;input.append(option);}input.value=values[f.id];input.onchange=()=>{values[f.id]=input.value;updateDirty();};}
 else{input=el('input');input.type=['uint64','nativeOrInt','presetOrDecimal'].includes(f.type)?'text':'number';input.value=values[f.id];if(f.min!=null)input.min=f.allowZero?0:f.min;if(f.max!=null)input.max=f.max;input.step=f.multipleOf??(f.type==='decimal'?'any':'1');input.oninput=()=>{values[f.id]=input.value;updateDirty();};}
 input.id=controlId;input.disabled=busy;row.append(desc,input);container.append(row);}
 if(!fields.length)container.append(el('p','empty',t('This mod has no configurable runtime settings.')));updateDirty();
}
function render(){document.documentElement.lang=lang;$('language').value=lang;document.querySelectorAll('[data-t]').forEach(e=>e.textContent=t(e.dataset.t));$('subtitle').textContent=t('Choose your mods. Backup, installation and verification run automatically.');$('search').placeholder=t('Search mods');$('settings-search').placeholder=t('Search settings');$('mod-count').textContent=data.catalog.mods.length;$('restore').textContent=t('Restore backup');$('import-profile').textContent=t('Import profile');$('export-profile').textContent=t('Export profile');$('game-path').textContent=view?.gamePath||t('No game folder selected yet');$('game-status').textContent=view?(view.running?t('Close the game before applying changes'):!view.payloadReady?t('Extract the complete ZIP before applying changes'):view.supported?t('Supported game build'):view.gamePath?t('Unsupported game build'):t('No game folder selected yet')):t('Browser preview — no game files accessed');$('version').textContent=data.catalog.suiteVersion;renderMods();renderFields();status();}
$('language').onchange=()=>{lang=$('language').value;localStorage.setItem('ds2-language',lang);render();};$('search').oninput=renderMods;$('settings-search').oninput=renderFields;$('advanced').onchange=renderFields;
$('select-none').onclick=()=>{selected.clear();renderMods();};$('reset').onclick=()=>{const mod=data.catalog.mods.find(m=>m.id===active);for(const f of data.fields.filter(f=>visibleField(f,mod)&&!f.managedByVariant&&!(mod.hiddenSettings||[]).includes(f.id)))values[f.id]=f.defaultValue;renderFields();};
$('rescan').onclick=async()=>{if(!dirty()||await ask('Discard unsaved changes and scan again?','Discard changes'))run(()=>inspect());};$('browse').onclick=async()=>{if(!dirty()||await ask('Discard unsaved changes and select another game folder?','Discard changes'))run(async()=>{const path=await invoke('choose_game');if(path)await inspect(path);});};
$('apply').onclick=()=>run(async()=>{
 if (selected.size && view.auxiliaryProxies.length && !$('proxy-confirm').checked) {
  $('proxy-review').scrollIntoView({block:'nearest'});
  throw Error(t("Check the files beside DS2.exe in Properties \u2192 Details. If unsure, leave this box unchecked."));
 }
 plan=await invoke('preview',{selected:[...selected],values,auxiliaryProxies:$('proxy-confirm').checked?view.auxiliaryProxies:[]});selected=new Set(plan.selected);renderMods();$('plan-list').replaceChildren(...plan.changes.map(c=>el('li','',t(c.reason)+' · '+c.name)));if(!plan.changes.length){if(!dirty()){message(t('No changes needed'));plan=null;return;}$('plan-list').append(el('li','',' '+t('Save settings profile only')));}$('review').showModal();});
$('cancel').onclick=()=>{$('review').close();plan=null;};$('confirm').onclick=()=>run(async()=>{if(!plan)return;const token=plan.token;plan=null;$('review').close();const result=await invoke('apply',{token});await inspect();message(t(result));});
$('restore').onclick=async()=>{if(await ask('Restore the last backup? Unsaved changes will be discarded.','Restore backup'))run(async()=>{const result=await invoke('restore');await inspect();message(result);});};
$('import-profile').onclick=async()=>{if(!dirty()||await ask('Discard unsaved changes and load a profile?','Discard changes'))run(async()=>{const imported=await invoke('import_profile');if(imported){values=imported;renderFields();}});};
$('export-profile').onclick=()=>run(()=>invoke('export_profile',{values}));
render();if(window.__TAURI__?.core?.invoke)run(()=>inspect());else message(t('Browser preview — no game files accessed'));
