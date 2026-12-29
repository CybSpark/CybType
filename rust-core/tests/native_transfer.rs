use cybtype_core::{parse_personal,correct_boundary,Mode};
#[test]
fn editor_generated_native_draft_is_valid_for_real_rust_parser() {
    let source=include_bytes!("../../tests/native-transfer.txt");
    let p=parse_personal(source).expect("offline native draft must parse without loss");
    assert_eq!(correct_boundary("ghbdtn ",Mode::Smart,&p).text,"ghbdtn ");
    assert_eq!(correct_boundary("дбр ",Mode::Lite,&p).text,"Добрый день ");
    assert_eq!(correct_boundary("link ",Mode::Smart,&p).text,"Пара слов, текст ");
    let mut invalid=source.to_vec();
    invalid.extend_from_slice(b"shortcut | bad | a | b\n");
    assert!(parse_personal(&invalid).is_err());
}
