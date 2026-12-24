-- Only native dialogs run here. The C launcher builds the ROM and handles Finder.
on run arguments
    set appTitle to "Initial D GBA Tour · ROM Builder 0.8.0"
    try
        activate
        set dialogStep to item 1 of arguments
        if dialogStep is "choose" then
            set intro to "Initial D GBA Tour for Game Boy Advance" & return & "v 0.8.0 · Audio + Rival · 32 MiB" & return & return & "Unofficial fan project by Bangoo." & return & "Select your language / 언어 선택"
            set languageChoice to button returned of (display dialog intro with title appTitle buttons {"Cancel", "English", "한국어"} default button "한국어" cancel button "Cancel")
            if languageChoice is "한국어" then
                set langCode to "ko"
                set gdPrompt to "원본 gds-0033.chd 파일을 선택하세요. 크기는 236,940,011바이트입니다."
                set savePrompt to "새 .gba 파일 이름을 지정하세요. 기존 파일은 덮어쓰지 않습니다."
                set readyText to "원본 GD 이미지를 확인하고 앱에 들어 있는 암호화된 게임 데이터를 복원합니다. 모든 처리는 이 Mac에서 진행됩니다." & return & return & "완료 창이 나타날 때까지 기다려 주세요."
                set badPath to "줄바꿈이 없는 파일 이름과 폴더를 선택하세요."
                set buildButton to "롬 만들기"
                set cancelButton to "취소"
            else
                set langCode to "en"
                set gdPrompt to "Select your original gds-0033.chd file (236,940,011 bytes)."
                set savePrompt to "Choose a new .gba filename. Existing files are never overwritten."
                set readyText to "This app checks your GD image and restores the encrypted game data bundled with the app. All processing stays on this Mac." & return & return & "Please wait for the completion dialog."
                set badPath to "Choose paths without line breaks."
                set buildButton to "Create ROM"
                set cancelButton to "Cancel"
            end if
            set gdPath to POSIX path of (choose file with prompt gdPrompt)
            set outputPath to POSIX path of (choose file name with prompt savePrompt default name "InitialD-GBA-Tour-v0.8.0-Audio-Rival.gba")
            if (gdPath contains linefeed) or (gdPath contains return) or (outputPath contains linefeed) or (outputPath contains return) then error badPath
            display dialog (readyText & return & return & outputPath) with title appTitle buttons {cancelButton, buildButton} default button buildButton cancel button cancelButton
            return langCode & linefeed & gdPath & linefeed & outputPath
        end if
        if dialogStep is not "result" then return ""
        set korean to (item 2 of arguments is "ko")
        set resultCode to (item 3 of arguments) as integer
        set outputPath to item 4 of arguments
        set messageText to item 5 of arguments
        if resultCode is not 0 then
            if korean then
                set explanation to "롬을 만들지 못했습니다."
                if resultCode is 1 or resultCode is 2 then set explanation to "앱의 게임 데이터가 없거나 손상되었습니다."
                if resultCode is 3 then set explanation to "사용 가능한 메모리가 부족합니다."
                if resultCode is 4 then set explanation to "원본 gds-0033.chd 파일을 확인하세요. 크기는 236,940,011바이트입니다."
                if resultCode is 5 then set explanation to "GD 이미지가 일치하지 않거나 앱의 데이터가 손상되었습니다."
                if resultCode is 6 then set explanation to "복원한 롬의 SHA-256 검증에 실패했습니다."
                if resultCode is 7 then set explanation to "폴더의 쓰기 권한과 여유 공간을 확인하세요."
                if resultCode is 8 then set explanation to "롬 생성을 취소했습니다."
                if resultCode is 9 then set explanation to "같은 이름의 파일이 있습니다. 다른 이름을 선택하세요."
                if resultCode is 10 then set explanation to "저장할 이름은 .gba로 끝나야 합니다."
                set messageText to explanation & return & return & messageText
            end if
            display dialog messageText with title appTitle buttons {"OK"} default button "OK" with icon caution
            return ""
        end if
        if korean then
            set showButton to "Finder에서 보기"
            set doneButton to "완료"
            set doneText to "롬 생성과 SHA-256 검증을 마쳤습니다." & return & return & "기존 세이브를 백업하세요. 플래시 카트리지에서는 저장 타입을 FLASH 128 KiB로 지정하세요."
        else
            set showButton to "Show in Finder"
            set doneButton to "Done"
            set doneText to "ROM created and verified with SHA-256." & return & return & "Back up your saves. Set your flash cartridge save type to FLASH 128 KiB."
        end if
        set resultButton to button returned of (display dialog (doneText & return & return & outputPath) with title appTitle buttons {doneButton, showButton} default button showButton)
        if resultButton is showButton then return "reveal"
    on error errorMessage number errorNumber
        if errorNumber is not -128 then display dialog errorMessage with title appTitle buttons {"OK"} default button "OK" with icon caution
    end try
    return ""
end run
