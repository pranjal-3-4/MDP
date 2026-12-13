const vscode = require('vscode');

function activate(context) {
  const timer = setTimeout(async () => {
    const wokwi = vscode.extensions.getExtension('Wokwi.wokwi-vscode');
    if (!wokwi) {
      vscode.window.showErrorMessage(
        'VoltIQ could not find the Wokwi Simulator extension. Install it in VS Code, then restart this launcher.'
      );
      return;
    }
    try {
      await vscode.commands.executeCommand('wokwi-vscode.start');
    } catch (error) {
      vscode.window.showErrorMessage(`VoltIQ could not start Wokwi: ${error}`);
    }
  }, 1500);
  context.subscriptions.push({ dispose: () => clearTimeout(timer) });
}

function deactivate() {}

module.exports = { activate, deactivate };
