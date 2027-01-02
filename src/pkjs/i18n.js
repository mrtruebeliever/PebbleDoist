// Settings-page translations + Clay config builder. Language index matches the
// watch side (src/c/i18n.h): 0=en, 1=nl, 2=fr, 3=de, 4=es.
var LANGS = ['en', 'nl', 'fr', 'de', 'es'];

var L = {
  en: {
    bg_label: 'Background', bg_light: 'Light', bg_dark: 'Dark', bg_watch: 'Follow the watch',
    bg_desc: 'Follow the watch: light or dark as its own Dark Mode (Settings > Themes on the watch). Needs PebbleOS 4.47; on an older watch the background stays light.',
    token_desc: 'Enter your Todoist API token (Todoist → Settings → Integrations → Developer). It stays on your phone only and is never sent to the watch.',
    token_label: 'API token', language: 'Language', automatic: 'Automatic (watch language)',
    font_label: 'Task titles size',
    font_auto: 'Automatic (watch text size)', font_small: 'Small', font_medium: 'Medium', font_large: 'Large',
    qc_label: 'Quick-complete', qc_desc: 'Press Select on a task to complete it right away (long-press opens the menu). Off: Select opens the menu. A task with subtasks opens its subtasks either way.',
    ds_label: 'Sound on completion', ds_desc: 'A short tone when you complete a task. Silent during Quiet Time or when the watch speaker is muted.',
    jn_label: 'Open Today at the current task', jn_desc: 'Today opens at the task that is planned now, or else at the next one. Only tasks with a time in Todoist count. Without a duration, a task counts as planned now until the next one starts, for an hour at most. Off: Today opens at the top.',
    projects_heading: 'Projects on the watch', projects_desc: 'Choose which lists appear on the watch.', projects_label: 'Projects',
    ql_heading: 'On Quick Launch', ql_desc: 'What the app shows when opened via Quick Launch (a normal launch always shows the overview).',
    start_label: 'Start screen', start_overview: 'Project overview', start_dictate: 'Dictate right away', start_project: 'Tasks of default project',
    default_label: 'Default project', today: 'Today', save: 'Save',
    tl_heading: 'Timeline', tl_label: 'Show on timeline',
    tl_desc: 'Show upcoming tasks (next 3 days) as pins on your Pebble timeline, with a reminder at the deadline.',
    sort_label: 'Order', sort_todoist: 'As in Todoist', sort_name: 'Alphabetical', sort_count: 'Most tasks first',
    sec_label: 'Collapse sections',
    sec_desc: 'How a section starts out. Fold or unfold one on the watch with Select or a tap and it stays that way. Changing this setting applies to all sections again.',
    ad_label: 'Include tasks without a time', ad_desc: 'Tasks with only a date appear at 8:00, with a reminder. Off: only tasks with a time.',
    notoken: 'Enter your token and save. Then reopen settings to choose your projects.'
  },
  nl: {
    bg_label: 'Achtergrond', bg_light: 'Licht', bg_dark: 'Donker', bg_watch: 'Volg het horloge',
    bg_desc: 'Volg het horloge: licht of donker zoals de Dark Mode van het horloge zelf (Settings > Themes op het horloge). Kan vanaf PebbleOS 4.47; op een ouder horloge blijft de achtergrond licht.',
    token_desc: 'Vul je Todoist API-token in (Todoist → Instellingen → Integraties → Ontwikkelaar). De token blijft alleen op je telefoon en wordt nooit naar het horloge gestuurd.',
    token_label: 'API-token', language: 'Taal', automatic: 'Automatisch (horlogetaal)',
    font_label: 'Taaktitelgrootte',
    font_auto: 'Automatisch (tekstgrootte horloge)', font_small: 'Klein', font_medium: 'Normaal', font_large: 'Groot',
    qc_label: 'Snel afvinken', qc_desc: 'Druk op Select bij een taak om ze meteen af te vinken (lang indrukken opent het menu). Uit: Select opent het menu. Een taak met subtaken opent altijd haar subtaken.',
    ds_label: 'Geluid bij afvinken', ds_desc: 'Een kort toontje als je een taak afvinkt. Stil tijdens Quiet Time of als de speaker van het horloge gedempt is.',
    jn_label: 'Vandaag openen bij de huidige taak', jn_desc: 'Vandaag opent bij de taak die nu gepland staat, of anders bij de volgende. Alleen taken met een uur in Todoist tellen mee. Zonder duur telt een taak als \'nu\' tot de volgende begint, en hoogstens een uur. Uit: Vandaag opent bovenaan.',
    projects_heading: 'Projecten op het horloge', projects_desc: 'Kies welke lijsten op de watch verschijnen.', projects_label: 'Projecten',
    ql_heading: 'Bij Quick Launch', ql_desc: 'Wat de app toont als je ze via Quick Launch opent (een gewone start toont altijd het overzicht).',
    start_label: 'Startscherm', start_overview: 'Projectoverzicht', start_dictate: 'Direct inspreken', start_project: 'Taken van standaardproject',
    default_label: 'Standaardproject', today: 'Vandaag', save: 'Opslaan',
    tl_heading: 'Timeline', tl_label: 'Op timeline tonen',
    tl_desc: 'Toon aankomende taken (komende 3 dagen) als pins op je Pebble-timeline, met een herinnering op de deadline.',
    sort_label: 'Volgorde', sort_todoist: 'Zoals in Todoist', sort_name: 'Alfabetisch', sort_count: 'Meeste taken eerst',
    sec_label: 'Secties inklappen',
    sec_desc: 'Hoe een sectie begint. Klap je er een in of uit op het horloge (met Select of een tik), dan blijft die zo. Wijzig je deze instelling, dan geldt ze weer voor alle secties.',
    ad_label: 'Ook taken zonder uur', ad_desc: 'Taken met alleen een datum staan om 8:00, met een herinnering. Uit: alleen taken met een uur.',
    notoken: 'Vul je token in en sla op. Heropen daarna de instellingen om je projecten te kiezen.'
  },
  fr: {
    bg_label: 'Arrière-plan', bg_light: 'Clair', bg_dark: 'Sombre', bg_watch: 'Suivre la montre',
    bg_desc: 'Suivre la montre : clair ou sombre selon son propre Dark Mode (Settings > Themes sur la montre). Demande PebbleOS 4.47 ; sur une montre plus ancienne, le fond reste clair.',
    token_desc: 'Saisissez votre jeton API Todoist (Todoist → Paramètres → Intégrations → Développeur). Il reste uniquement sur votre téléphone et n\'est jamais envoyé à la montre.',
    token_label: 'Jeton API', language: 'Langue', automatic: 'Automatique (langue de la montre)',
    font_label: 'Taille des titres',
    font_auto: 'Automatique (taille du texte de la montre)', font_small: 'Petit', font_medium: 'Moyen', font_large: 'Grand',
    qc_label: 'Complétion rapide', qc_desc: 'Appuyez sur Sélection sur une tâche pour la terminer aussitôt (appui long ouvre le menu). Désactivé : Sélection ouvre le menu. Une tâche avec des sous-tâches ouvre toujours celles-ci.',
    ds_label: 'Son à la complétion', ds_desc: 'Un court son quand vous terminez une tâche. Muet pendant Quiet Time ou si le haut-parleur de la montre est coupé.',
    jn_label: 'Ouvrir Aujourd\'hui sur la tâche en cours', jn_desc: 'Aujourd\'hui s\'ouvre sur la tâche prévue maintenant, sinon sur la suivante. Seules les tâches avec une heure dans Todoist comptent. Sans durée, une tâche compte comme en cours jusqu\'au début de la suivante, une heure au maximum. Désactivé : ouverture en haut de la liste.',
    projects_heading: 'Projets sur la montre', projects_desc: 'Choisissez les listes à afficher sur la montre.', projects_label: 'Projets',
    ql_heading: 'Au lancement rapide', ql_desc: 'Ce que l\'app affiche quand elle est ouverte via Quick Launch (un lancement normal affiche toujours l\'aperçu).',
    start_label: 'Écran de démarrage', start_overview: 'Aperçu des projets', start_dictate: 'Dicter directement', start_project: 'Tâches du projet par défaut',
    default_label: 'Projet par défaut', today: 'Aujourd\'hui', save: 'Enregistrer',
    tl_heading: 'Timeline', tl_label: 'Afficher sur la timeline',
    tl_desc: 'Affiche les tâches à venir (3 prochains jours) comme des pins sur la timeline Pebble, avec un rappel à l\'échéance.',
    sort_label: 'Ordre', sort_todoist: 'Comme dans Todoist', sort_name: 'Alphabétique', sort_count: 'Le plus de tâches d\'abord',
    sec_label: 'Replier les sections',
    sec_desc: 'État de départ d\'une section. Repliez ou dépliez-la sur la montre avec Sélection ou en la touchant : elle reste ainsi. Modifier ce réglage l\'applique à nouveau à toutes les sections.',
    ad_label: 'Inclure les tâches sans heure', ad_desc: 'Les tâches avec une date seule apparaissent à 8:00, avec un rappel. Désactivé : uniquement les tâches avec une heure.',
    notoken: 'Saisissez votre jeton et enregistrez. Rouvrez ensuite les réglages pour choisir vos projets.'
  },
  de: {
    bg_label: 'Hintergrund', bg_light: 'Hell', bg_dark: 'Dunkel', bg_watch: 'Wie die Uhr',
    bg_desc: 'Wie die Uhr: hell oder dunkel nach ihrem eigenen Dark Mode (Settings > Themes auf der Uhr). Braucht PebbleOS 4.47; auf einer älteren Uhr bleibt der Hintergrund hell.',
    token_desc: 'Gib deinen Todoist API-Token ein (Todoist → Einstellungen → Integrationen → Entwickler). Er bleibt nur auf deinem Telefon und wird nie an die Uhr gesendet.',
    token_label: 'API-Token', language: 'Sprache', automatic: 'Automatisch (Uhrsprache)',
    font_label: 'Aufgabentitelgröße',
    font_auto: 'Automatisch (Textgröße der Uhr)', font_small: 'Klein', font_medium: 'Mittel', font_large: 'Groß',
    qc_label: 'Schnell-Erledigen', qc_desc: 'Auf einer Aufgabe Select drücken, um sie sofort zu erledigen (langer Druck öffnet das Menü). Aus: Select öffnet das Menü. Eine Aufgabe mit Teilaufgaben öffnet immer diese.',
    ds_label: 'Ton beim Erledigen', ds_desc: 'Ein kurzer Ton, wenn du eine Aufgabe erledigst. Stumm während Quiet Time oder wenn der Lautsprecher der Uhr stummgeschaltet ist.',
    jn_label: 'Heute bei der aktuellen Aufgabe öffnen', jn_desc: 'Heute öffnet bei der Aufgabe, die jetzt geplant ist, sonst bei der nächsten. Es zählen nur Aufgaben mit Uhrzeit in Todoist. Ohne Dauer gilt eine Aufgabe als aktuell, bis die nächste beginnt, höchstens eine Stunde. Aus: Heute öffnet ganz oben.',
    projects_heading: 'Projekte auf der Uhr', projects_desc: 'Wähle, welche Listen auf der Uhr erscheinen.', projects_label: 'Projekte',
    ql_heading: 'Bei Quick Launch', ql_desc: 'Was die App beim Öffnen über Quick Launch zeigt (ein normaler Start zeigt immer die Übersicht).',
    start_label: 'Startbildschirm', start_overview: 'Projektübersicht', start_dictate: 'Sofort diktieren', start_project: 'Aufgaben des Standardprojekts',
    default_label: 'Standardprojekt', today: 'Heute', save: 'Speichern',
    tl_heading: 'Timeline', tl_label: 'In Timeline anzeigen',
    tl_desc: 'Anstehende Aufgaben (nächste 3 Tage) als Pins in der Pebble-Timeline anzeigen, mit Erinnerung zum Fälligkeitstermin.',
    sort_label: 'Reihenfolge', sort_todoist: 'Wie in Todoist', sort_name: 'Alphabetisch', sort_count: 'Meiste Aufgaben zuerst',
    sec_label: 'Abschnitte einklappen',
    sec_desc: 'Wie ein Abschnitt anfangs erscheint. Klappst du ihn auf der Uhr mit Select oder per Tippen ein oder aus, bleibt er so. Eine Änderung hier gilt wieder für alle Abschnitte.',
    ad_label: 'Auch Aufgaben ohne Uhrzeit', ad_desc: 'Aufgaben mit nur einem Datum erscheinen um 8:00, mit Erinnerung. Aus: nur Aufgaben mit Uhrzeit.',
    notoken: 'Token eingeben und speichern. Öffne danach die Einstellungen erneut, um deine Projekte zu wählen.'
  },
  es: {
    bg_label: 'Fondo', bg_light: 'Claro', bg_dark: 'Oscuro', bg_watch: 'Seguir el reloj',
    bg_desc: 'Seguir el reloj: claro u oscuro según su propio Dark Mode (Settings > Themes en el reloj). Requiere PebbleOS 4.47; en un reloj más antiguo, el fondo queda claro.',
    token_desc: 'Introduce tu token de API de Todoist (Todoist → Ajustes → Integraciones → Desarrollador). Permanece solo en tu teléfono y nunca se envía al reloj.',
    token_label: 'Token de API', language: 'Idioma', automatic: 'Automático (idioma del reloj)',
    font_label: 'Tamaño de títulos',
    font_auto: 'Automático (tamaño de texto del reloj)', font_small: 'Pequeño', font_medium: 'Mediano', font_large: 'Grande',
    qc_label: 'Completar rápido', qc_desc: 'Pulsa Select en una tarea para completarla al instante (mantén pulsado para el menú). Desactivado: Select abre el menú. Una tarea con subtareas siempre abre sus subtareas.',
    ds_label: 'Sonido al completar', ds_desc: 'Un tono breve al completar una tarea. Silencio durante Quiet Time o si el altavoz del reloj está silenciado.',
    jn_label: 'Abrir Hoy en la tarea actual', jn_desc: 'Hoy se abre en la tarea prevista para ahora o, si no hay, en la siguiente. Solo cuentan las tareas con hora en Todoist. Sin duración, una tarea cuenta como actual hasta que empieza la siguiente, una hora como máximo. Desactivado: Hoy se abre arriba del todo.',
    projects_heading: 'Proyectos en el reloj', projects_desc: 'Elige qué listas aparecen en el reloj.', projects_label: 'Proyectos',
    ql_heading: 'Con Quick Launch', ql_desc: 'Lo que muestra la app al abrirla con Quick Launch (un inicio normal siempre muestra el resumen).',
    start_label: 'Pantalla de inicio', start_overview: 'Resumen de proyectos', start_dictate: 'Dictar directamente', start_project: 'Tareas del proyecto predeterminado',
    default_label: 'Proyecto predeterminado', today: 'Hoy', save: 'Guardar',
    tl_heading: 'Timeline', tl_label: 'Mostrar en la timeline',
    tl_desc: 'Muestra las tareas próximas (próximos 3 días) como pines en la timeline de Pebble, con un recordatorio en la fecha límite.',
    sort_label: 'Orden', sort_todoist: 'Como en Todoist', sort_name: 'Alfabético', sort_count: 'Más tareas primero',
    sec_label: 'Contraer secciones',
    sec_desc: 'Cómo aparece una sección al principio. Si la contraes o despliegas en el reloj con Select o tocándola, se queda así. Cambiar este ajuste lo aplica de nuevo a todas las secciones.',
    ad_label: 'Incluir tareas sin hora', ad_desc: 'Las tareas con solo una fecha aparecen a las 8:00, con un recordatorio. Desactivado: solo tareas con hora.',
    notoken: 'Introduce tu token y guarda. Luego vuelve a abrir los ajustes para elegir tus proyectos.'
  }
};

function isSelected(id, sel) {
  for (var i = 0; i < (sel || []).length; i++) { if (sel[i].id === id) return true; }
  return false;
}

// langIdx: current UI language; allProjects: [{id,name}] or null; snap: prefill state.
function buildConfig(langIdx, allProjects, snap) {
  snap = snap || {};
  var s = L[LANGS[langIdx] || 'en'];

  var items = [
    { type: 'heading', defaultValue: 'PebbleDoist' },
    { type: 'section', items: [
      { type: 'heading', defaultValue: 'Todoist' },
      { type: 'text', defaultValue: s.token_desc },
      { type: 'input', messageKey: 'TODOIST_TOKEN', label: s.token_label,
        defaultValue: snap.token || '', attributes: { type: 'password', placeholder: '0123abcd…' } }
    ] },
    { type: 'section', items: [
      { type: 'select', messageKey: 'LANGUAGE', label: s.language,
        defaultValue: (snap.langRaw != null && snap.langRaw !== '') ? String(snap.langRaw) : '255',
        options: [
          { label: s.automatic, value: '255' },
          { label: 'English', value: '0' },
          { label: 'Nederlands', value: '1' },
          { label: 'Français', value: '2' },
          { label: 'Deutsch', value: '3' },
          { label: 'Español', value: '4' }
        ] },
      { type: 'select', messageKey: 'BACKGROUND', label: s.bg_label,
        defaultValue: String(snap.background || 0),
        options: [
          { label: s.bg_light, value: '0' },
          { label: s.bg_dark, value: '1' },
          { label: s.bg_watch, value: '2' }
        ], description: s.bg_desc },
      { type: 'select', messageKey: 'FONT_SIZE', label: s.font_label,
        defaultValue: String(snap.fontSize != null ? snap.fontSize : 3),
        options: [
          { label: s.font_auto, value: '3' },
          { label: s.font_small, value: '0' },
          { label: s.font_medium, value: '1' },
          { label: s.font_large, value: '2' }
        ] },
      { type: 'toggle', messageKey: 'QUICK_COMPLETE', label: s.qc_label,
        defaultValue: !!snap.quickComplete },
      { type: 'text', defaultValue: s.qc_desc },
      { type: 'toggle', messageKey: 'DONE_SOUND', label: s.ds_label,
        defaultValue: !!snap.doneSound },
      { type: 'text', defaultValue: s.ds_desc },
      { type: 'toggle', messageKey: 'JUMP_NOW', label: s.jn_label,
        defaultValue: !!snap.jumpNow },
      { type: 'text', defaultValue: s.jn_desc }
    ] }
  ];

  if (allProjects && allProjects.length) {
    var names = allProjects.map(function (p) { return p.name; });
    var flags = allProjects.map(function (p) { return isSelected(p.id, snap.sel); });

    items.push({ type: 'section', items: [
      { type: 'heading', defaultValue: s.projects_heading },
      { type: 'text', defaultValue: s.projects_desc },
      { type: 'checkboxgroup', messageKey: 'PROJECTS_SEL', label: s.projects_label,
        options: names, defaultValue: flags },
      { type: 'select', messageKey: 'PROJECT_SORT', label: s.sort_label,
        defaultValue: String(snap.projectSort || 0),
        options: [
          { label: s.sort_todoist, value: '0' },
          { label: s.sort_name, value: '1' },
          { label: s.sort_count, value: '2' }
        ] },
      { type: 'toggle', messageKey: 'SECTIONS_COLLAPSED', label: s.sec_label,
        defaultValue: !!snap.sectionsCollapsed },
      { type: 'text', defaultValue: s.sec_desc }
    ] });

    var defOptions = [{ label: s.today, value: 'today' }];
    allProjects.forEach(function (p) { defOptions.push({ label: p.name, value: String(p.id) }); });

    items.push({ type: 'section', items: [
      { type: 'heading', defaultValue: s.ql_heading },
      { type: 'text', defaultValue: s.ql_desc },
      { type: 'select', messageKey: 'START_VIEW', label: s.start_label,
        defaultValue: String(snap.startView || 0),
        options: [
          { label: s.start_overview, value: '0' },
          { label: s.start_dictate, value: '1' },
          { label: s.start_project, value: '2' }
        ] },
      { type: 'select', messageKey: 'DEFAULT_PROJECT', label: s.default_label,
        defaultValue: snap.defId || 'today', options: defOptions }
    ] });

    items.push({ type: 'section', items: [
      { type: 'heading', defaultValue: s.tl_heading },
      { type: 'text', defaultValue: s.tl_desc },
      { type: 'toggle', messageKey: 'TIMELINE_ENABLED', label: s.tl_label,
        defaultValue: !!snap.tlEnabled },
      { type: 'toggle', messageKey: 'TIMELINE_ALLDAY', label: s.ad_label,
        defaultValue: snap.tlAllDay !== false },
      { type: 'text', defaultValue: s.ad_desc }
    ] });
  } else {
    items.push({ type: 'section', items: [
      { type: 'text', defaultValue: s.notoken }
    ] });
  }

  items.push({ type: 'submit', defaultValue: s.save });
  return items;
}

module.exports = { LANGS: LANGS, buildConfig: buildConfig };
