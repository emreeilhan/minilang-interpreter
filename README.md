# MiniLang Interpreter

CS3005 Systems Programming dönem projesi. MiniLang, C ile geliştirilecek bir komut satırı interpreter’ıdır. Kaynak dosyası lexer ile token’lara ayrılır, parser ile bir abstract syntax tree (AST) oluşturulur ve interpreter AST’yi yürütür.

## İş bölümü

| Sorumlu | Geliştirme | Test ve rapor |
| --- | --- | --- |
| Emre İlhan | Dosya okuma, lexer, token yapısı, parser, AST, `--tokens` ve `--ast` çıktıları | Lexer ve parser testleri. Raporda token, grammar ve AST tasarımı. |
| Ufuk Şahin | Runtime environment, scope, değişken yönetimi, AST yürütme, `print`, execution-step limit ve CLI | Runtime ve limit testleri, benchmark runner ve ham ölçüm kaydı. Raporda scope ve yürütme. |
| Birlikte | Modül arayüzleri, bellek sahipliği, hata formatı ve entegrasyon | Karşılıklı review, uçtan uca testler, performans deneylerinin planı ve değerlendirmesi, demo. |

## Git akışı

1. Her görev için güncel `main` üzerinden bir branch açın.
2. `main`e yönelik bir pull request açın. PR açıklamasına değişikliği ve yapılan kontrolleri yazın.
3. Diğer ekip üyesinin onayını alın ve review konuşmalarını kapatın. İncelenen değişiklikler güncellenirse yeniden onay alın.
4. PR’ı merge commit ile birleştirin ve katkı kaydına PR bağlantısını ekleyin.
