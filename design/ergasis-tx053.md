# TX-053 · принятый Mark all as read в Table

Используется существующая кнопка Board по принятым D051–053 и D050. Источники:

- [06 Mark all](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=02fadef8-3a79-8028-8009-1e0307113379&selection=02fadef8-3a79-8028-8009-1e03448b1bc3)
- [07 Due scope](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=02fadef8-3a79-8028-8009-1e0307113379&selection=02fadef8-3a79-8028-8009-1e03532949b2)
- [08 Search](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=02fadef8-3a79-8028-8009-1e0307113379&selection=02fadef8-3a79-8028-8009-1e0356f13d51)
- [09 Cleared](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=02fadef8-3a79-8028-8009-1e0307113379&selection=02fadef8-3a79-8028-8009-1e03611a8811)
- [D050 полно-высотные состояния](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=e438eece-7bcf-8093-8009-1e0c8c8db3f1)

Due 116×28, Mark 116×28, Open tasks 120×28, промежутки 8 px, y46 в закрытой таблице. Mark имеет текст 12 px, mint и тёмную зелёную подложку в активном состоянии, muted при отсутствии активных событий, выраженный focus. Подсказка полного проектного действия появляется при наведении или клавиатурном фокусе, в текстовом поиске кнопка скрывается. Принятая подложка D050 сохраняет положение всех элементов и блокирует действия до закрытия карточки. Источники, readback, PNG и проверка состояний в `ergasis/TX-063/tx051-053-design/penpot` и `ergasis/TX-063/tx051-053-d050-handoff/penpot` общего checkout.
